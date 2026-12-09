#include "node.h"

// Inicialização dos objetos globais
painlessMesh mesh;
Scheduler userScheduler;
IRsend irsend(IR_SEND_PIN);

std::vector<Agendamento> listaAgendamentos;

String myID;
bool powerStatus = false;
int temperaturaAtual = 25;
int temperaturaAlvo = 25;

// Medição do enlace (RSSI/SNR): nodeId da ponte, aprendido de quem repassa as
// mensagens da central, e a tarefa que manda a medida para ela a cada 10 s.
uint32_t nodeIdPonte = 0;
Task tarefaMetricas(10000, TASK_FOREVER, &enviarMetricasEnlace);

// Entrega confiável (tarefa 2): "seq" do último Dispatch executado, para não
// disparar o IR de novo quando a central reenviar a mesma mensagem.
long ultimoSeqExecutado = -1;
Task tarefaChecagem(5000, TASK_FOREVER, &checarAgendamentos);
Task tarefaPedirHora(30000, TASK_FOREVER, &pedirHoraSeNecessario);

// =======================================================================
// Diferenças entre ESP8266 e ESP32
// =======================================================================

// Identificador de fábrica da placa (os 3 últimos bytes do MAC), usado no ID
// padrão "CI-xxxxxx". Na ESP32 não existe ESP.getChipId(), então o valor é
// montado a partir do MAC gravado no eFuse, igual ao que a ESP8266 devolve.
uint32_t idDaPlaca() {
#if defined(ESP32)
  uint64_t mac = ESP.getEfuseMac(); // byte 0 do MAC fica no bit menos significativo
  uint32_t id = 0;
  for (int i = 0; i < 3; i++) {
    id = (id << 8) | ((mac >> (8 * (3 + i))) & 0xFF);
  }
  return id;
#else
  return ESP.getChipId();
#endif
}

// Nomes (sem a "/" inicial) dos arquivos na raiz da flash. A ESP8266 usa
// LittleFS.openDir() e a ESP32 só tem File::openNextFile().
std::vector<String> listarArquivosFlash() {
  std::vector<String> nomes;
#if defined(ESP32)
  File raiz = LittleFS.open("/");
  if (!raiz || !raiz.isDirectory()) return nomes;
  File f = raiz.openNextFile();
  while (f) {
    if (!f.isDirectory()) {
      String nome = f.name();
      if (nome.startsWith("/")) nome = nome.substring(1); // cores antigos devolvem o caminho
      nomes.push_back(nome);
    }
    f.close();
    f = raiz.openNextFile();
  }
  raiz.close();
#else
  Dir dir = LittleFS.openDir("/");
  while (dir.next()) {
    nomes.push_back(dir.fileName());
  }
#endif
  return nomes;
}

// =======================================================================
// Função auxiliar para imprimir dados da flash na Serial.
// Só compila com -D DEBUG_FLASH: despejar todos os códigos na serial a cada
// Add_Code bloqueava o nó por vários segundos e travava o mesh.update().
// =======================================================================
#ifdef DEBUG_FLASH
void imprimirArquivosFlash() {
  Serial.println("\n==================================================");
  Serial.println("[LITTLEFS] LISTANDO ARQUIVOS SALVOS NA FLASH");
  Serial.println("==================================================");

  int contadorDeArquivos = 0;

  for (const String &nomeArquivo : listarArquivosFlash()) {
    File f = LittleFS.open("/" + nomeArquivo, "r");
    if (f) {
      size_t tamanho = f.size();
      Serial.printf("-> Arquivo: '%s' (%u bytes)\n", nomeArquivo.c_str(), (unsigned) tamanho);
      Serial.print("   Conteudo: ");
      while (f.available()) {
        Serial.write(f.read());
      }
      Serial.println("\n--------------------------------------------------");
      f.close();
    }
    contadorDeArquivos++;
  }

  if (contadorDeArquivos == 0) {
    Serial.println("Nenhum arquivo encontrado na memoria Flash!");
  } else {
    Serial.printf("Total de %d arquivo(s) encontrado(s).\n", contadorDeArquivos);
  }
  Serial.println("==================================================\n");
}
#endif

// =======================================================================
// Envio de Status para a Central
// =======================================================================

// =======================================================================
// Medição do enlace: RSSI e SNR
// =======================================================================
// RSSI = WiFi.RSSI(): sinal do enlace de estação, isto é, do nó com o "pai"
// dele na árvore da malha. Sem estação conectada não há medida.
bool lerRssi(int &rssi) {
  if (WiFi.status() != WL_CONNECTED) return false;
  rssi = WiFi.RSSI();
  return rssi >= -100 && rssi <= -1;
}

#if defined(ESP32)
// SNR (só na ESP32): o rádio informa o piso de ruído do canal em cada quadro
// recebido. O modo promíscuo fica só com quadros de gerência (beacons, que
// chegam a cada ~100 ms) para o callback custar pouco. SNR = RSSI do enlace -
// piso de ruído. A ESP8266 não informa o ruído, então lá não há SNR.
volatile float pisoRuidoDBm = NAN;

void receberDadosWiFi(void *buf, wifi_promiscuous_pkt_type_t tipo) {
  if (buf == nullptr) return;
  wifi_promiscuous_pkt_t *pacote = (wifi_promiscuous_pkt_t *)buf;
  int ruido = pacote->rx_ctrl.noise_floor;

  // No core Arduino 2.x (ESP-IDF 4.4) o noise_floor já vem em dBm (~ -93 na
  // bancada): dividir por 4 dava -23 e um SNR de 2 dB com RSSI de -21. Só
  // aceita valores plausíveis de piso de ruído.
  if (ruido >= -110 && ruido <= -60) pisoRuidoDBm = (float)ruido;
}

bool lerSnr(int rssi, float &snr) {
  float ruido = pisoRuidoDBm;
  if (isnan(ruido) || ruido >= 0) return false;
  snr = rssi - ruido;
  return true;
}
#endif

// Coloca "rssi" (e "snr" na ESP32) na mensagem, se houver medida válida.
void anexarMetricas(JsonDocument &doc) {
  int rssi;
  if (!lerRssi(rssi)) return;
  doc["rssi"] = rssi;
#if defined(ESP32)
  float snr;
  if (lerSnr(rssi, snr)) doc["snr"] = roundf(snr * 10) / 10;
#endif
}

// A cada 10 s: {"command":"Link_Metrics","id":"CI102","rssi":-61[,"snr":24.5]}
// por sendSingle para a ponte, que guarda a medida e a manda na Topologia.
void enviarMetricasEnlace() {
  if (nodeIdPonte == 0) return;

  JsonDocument doc;
  doc["command"] = "Link_Metrics";
  doc["id"] = myID;
  anexarMetricas(doc);
  if (!doc["rssi"].is<int>()) return;

  String json;
  serializeJson(doc, json);
  mesh.sendSingle(nodeIdPonte, json);
}

void enviarStatusCentral() {
  JsonDocument docStatus;
  
  docStatus["command"] = "status_update"; 
  docStatus["id"] = myID;
  docStatus["status"] = powerStatus ? "Ligado" : "Desligado";
  docStatus["temp"] = temperaturaAlvo;
  anexarMetricas(docStatus);

  String statusJSON;
  serializeJson(docStatus, statusJSON);

  mesh.sendBroadcast(statusJSON);
}

// =======================================================================
// Recepção e Processamento de Mensagens
// =======================================================================
void mensagensRecebidas(uint32_t nodeId_de_quem_enviou, String &msg) {
  JsonDocument filter;
  filter["command"]   = true;
  filter["id"]        = true;
  filter["new_id"]    = true;
  
  filter["timestamp"] = true; 
  filter["dia"]       = true;
  filter["hora"]      = true;
  filter["code"]      = true;
  filter["seq"]       = true;

  JsonDocument docBasico;
  deserializeJson(docBasico, msg, DeserializationOption::Filter(filter));

  String command = docBasico["command"];

  // Tudo o que vem da central passa pela ponte: quem repassou é a ponte. As
  // mensagens que os outros nós mandam (por broadcast) não contam.
  if (command != "status_update" && command != "Need_Time" &&
      command != "Resposta_ID" && command != "Link_Metrics" &&
      command != "Ack" && command != "Pong" && command.length() > 0) {
    nodeIdPonte = nodeId_de_quem_enviou;
  }

  // --- TRATAMENTO: PING (medição da malha, tarefa 3) ---
  // Fica logo no começo e responde na hora: qualquer atraso aqui (Serial.print,
  // outro processamento) entraria no RTT medido.
  if (command == "Ping" && docBasico["id"] == myID) {
    JsonDocument docPong;
    docPong["command"] = "Pong";
    docPong["de"]      = myID;
    docPong["seq"]     = docBasico["seq"];
    anexarMetricas(docPong);
    String pongJSON;
    serializeJson(docPong, pongJSON);
    mesh.sendSingle(nodeId_de_quem_enviou, pongJSON);
    return;
  }

  // --- TRATAMENTO: REQUISIÇÃO DE ID ---
  if (command == "Require_IDs") {
    Serial.println("A Central pediu meu ID. Respondendo...");
    JsonDocument docResposta;
    docResposta["command"] = "Resposta_ID";
    docResposta["id"] = myID;
    String respostaJSON;
    serializeJson(docResposta, respostaJSON);
    mesh.sendSingle(nodeId_de_quem_enviou, respostaJSON);
  }
  
  // --- TRATAMENTO: MUDANÇA DE ID ---
  if (command == "Change_ID" && docBasico["id"] == myID) {
    String novoID = docBasico["new_id"].as<String>();

    if (novoID.length() > 0) {
        Serial.printf("Alterando ID de '%s' para '%s'\n", myID.c_str(), novoID.c_str());
        myID = novoID;

        File f = LittleFS.open("/nodeID.txt", "w"); //[cite: 2]
        if (f) {
            f.print(myID);
            f.close();
        }

        JsonDocument docResposta;
        docResposta["command"] = "Resposta_ID";
        docResposta["id"]      = myID;
        String respostaJSON;
        serializeJson(docResposta, respostaJSON);
        mesh.sendSingle(nodeId_de_quem_enviou, respostaJSON);
    }
  }

  // --- TRATAMENTO: SINCRONIZAÇÃO DE TEMPO ---
  if (command == "Sync_Time") {
    time_t epochTime = docBasico["timestamp"].as<long>(); 

    struct timeval tv;
    tv.tv_sec = epochTime;
    tv.tv_usec = 0;
    settimeofday(&tv, NULL); 

    Serial.println("Relógio interno atualizado com sucesso via Mesh!");
  }

  // --- TRATAMENTO: RECEBER AGENDAMENTO ---
  if (command == "Add_Schedule" && docBasico["id"] == myID) {
      int8_t diaNum = docBasico["dia"].as<int>(); 
      String horaStr = docBasico["hora"].as<String>();
      String codigo = docBasico["code"].as<String>();

      int separador = horaStr.indexOf(':');
      if (separador != -1) {
          int8_t h = horaStr.substring(0, separador).toInt();
          int8_t m = horaStr.substring(separador + 1).toInt();

          Agendamento novoAgendamento = {diaNum, h, m, codigo, false};
          listaAgendamentos.push_back(novoAgendamento);
          salvarAgendamento(novoAgendamento);

          Serial.printf("Agendamento salvo: Dia %d às %02d:%02d para código %s\n", 
                        diaNum, h, m, codigo.c_str());
      }
  }

  // --- TRATAMENTO: LIMPAR MEMÓRIA (Proteger nodeID.txt) ---
  if (command == "Clear_Memory" && docBasico["id"] == myID) {
      listaAgendamentos.clear(); 
      
      // CORREÇÃO: Remove todos os arquivos exceto nodeID.txt
      // A lista é montada antes de apagar: remover arquivos no meio da
      // varredura do diretório pode pular entradas na ESP32.
      for (const String &nomeArquivo : listarArquivosFlash()) {
          if (nomeArquivo != "nodeID.txt") {
              LittleFS.remove("/" + nomeArquivo);
          }
      }
      Serial.println("Memória RAM e arquivos de códigos limpos. ID protegido.");

#ifdef DEBUG_FLASH
      imprimirArquivosFlash();
#endif
  }

  // --- TRATAMENTO: SALVAR CÓDIGO NOVO NA FLASH ---
  if (command == "Add_Code" && docBasico["id"] == myID) {
    DynamicJsonDocument docRaw(4096); // Alocação robusta para códigos longos[cite: 2]
    DeserializationError erro = deserializeJson(docRaw, msg);
      
    if (!erro) {
        if (docRaw.containsKey("name") && docRaw.containsKey("raw")) {
            String nome = docRaw["name"].as<String>();
            String raw = docRaw["raw"].as<String>();
              
            File f = LittleFS.open("/" + nome + ".txt", "w"); //[cite: 2]
            if (f) {
                f.print(raw);
                f.close();
                Serial.printf("Código IR '%s' salvo no arquivo /%s.txt\n", nome.c_str(), nome.c_str());

#ifdef DEBUG_FLASH
                imprimirArquivosFlash();
#endif
            } else {
                Serial.println("Erro ao criar arquivo na Flash!");
            }
        } else {
            Serial.println("Erro: JSON recebido não possui 'name' ou 'raw'.");
        }
    } else {
        Serial.print("Falha ao ler JSON gigante do Add_Code: ");
        Serial.println(erro.c_str()); 
    }
}

  // --- TRATAMENTO: DISPARO MANUAL ---
  if (command == "Dispatch" && docBasico["id"] == myID) {
      JsonDocument docRaw;
      deserializeJson(docRaw, msg);

      // Entrega confiável (tarefa 2). Sem "seq" = formato antigo: executa
      // normalmente e não responde Ack.
      const bool temSeq = docRaw["seq"].is<long>();
      const long seqRecebido = temSeq ? docRaw["seq"].as<long>() : 0;

      // Mesmo seq do último comando executado = a central reenviou porque o Ack
      // se perdeu. Responde o Ack de novo e sai SEM disparar o IR outra vez.
      if (temSeq && seqRecebido == ultimoSeqExecutado) {
          Serial.printf("[ACK] seq %ld repetido: nao executa de novo, reenvia o Ack\n", seqRecebido);
          responderAck(nodeId_de_quem_enviou, seqRecebido);
          return;
      }

      if (docRaw.containsKey("raw")) {
          const char* rawStr = docRaw["raw"];
          Serial.printf("[DEBUG ESP] Recebido comando manual pela rede. Tamanho da string: %d caracteres.\n", strlen(rawStr));
          dispararStringRaw(rawStr);
      } 
      else if (docRaw.containsKey("name")) {
          String nomeComando = docRaw["name"].as<String>();
          Serial.printf("[DEBUG ESP] Disparo pela Flash solicitado. Arquivo: %s\n", nomeComando.c_str());
          dispararCodigoSalvo(nomeComando);
      } else {
          Serial.println("[DEBUG ESP] Comando 'Dispatch' recebido, mas não havia 'raw' nem 'name'.");
      }

      if (docRaw.containsKey("status")) powerStatus = (docRaw["status"] == "Ligado");
      if (docRaw.containsKey("temp")) temperaturaAlvo = docRaw["temp"].as<int>();
      
      enviarStatusCentral();

      // O Ack só sai depois do IR disparado: confirma a EXECUÇÃO, não só o recebimento.
      if (temSeq) {
          ultimoSeqExecutado = seqRecebido;
          responderAck(nodeId_de_quem_enviou, seqRecebido);
      }
  }
}

// =======================================================================
// Confirmação de entrega (tarefa 2)
// =======================================================================
// Vai por sendSingle para quem mandou (a ponte), que imprime tudo o que recebe
// da malha na serial; a central lê o Ack de lá. Não usar broadcast.
void responderAck(uint32_t para, long seq) {
  JsonDocument docAck;
  docAck["command"] = "Ack";
  docAck["de"]      = myID;
  docAck["seq"]     = seq;

  String ackJSON;
  serializeJson(docAck, ackJSON);
  mesh.sendSingle(para, ackJSON);
}

void dispararStringRaw(const char* rawStr) { 
  int count = 1;
  for (int i = 0; rawStr[i] != '\0'; i++) {
    if (rawStr[i] == ',') count++;
  }

  Serial.printf("[DEBUG ESP] Preparando para atirar... Array IR com %d posições.\n", count);

  uint16_t* pRaw = new uint16_t[count];
  
  if (pRaw != nullptr) {
    int index = 0;
    int currentVal = 0;
    
    for (int i = 0; rawStr[i] != '\0'; i++) {
      if (rawStr[i] == ',') {
        pRaw[index++] = currentVal;
        currentVal = 0; 
      } else if (isDigit(rawStr[i])) {
        currentVal = (currentVal * 10) + (rawStr[i] - '0');
      }
    }
    pRaw[index] = currentVal; 

    irsend.sendRaw(pRaw, count, 38);
    yield();
    delete[] pRaw;
    
    Serial.println("[DEBUG ESP] POU! Disparo IR executado com sucesso!");
  } else {
    Serial.println("[DEBUG ESP] ERRO CRÍTICO: Sem heap para o array IR!");
  }
}

void dispararCodigoSalvo(String nomeCodigo) {
  String caminhoArquivo = "/" + nomeCodigo + ".txt";
  File f = LittleFS.open(caminhoArquivo, "r");

  if (!f) {
    Serial.printf("[DEBUG ESP] Erro: Arquivo '%s' não encontrado na Flash!\n", caminhoArquivo.c_str());
    return;
  }

  Serial.printf("[DEBUG ESP] Iniciando disparo do agendamento: %s\n", caminhoArquivo.c_str());

  while (f.available()) {
    String linhaRaw = f.readStringUntil('\n');
    linhaRaw.trim(); 
    
    if (linhaRaw.length() > 0) {
      dispararStringRaw(linhaRaw.c_str());
      delay(250); 
    }
  }
  
  f.close();
  Serial.println("[DEBUG ESP] Sequência de disparo do agendamento finalizada!");
}

// =======================================================================
// Relógio e persistência dos agendamentos
// =======================================================================
bool relogioValido() {
  time_t agora = time(nullptr);
  struct tm infoTempo;
  localtime_r(&agora, &infoTempo);
  return infoTempo.tm_year + 1900 >= 2000;
}

// Depois de um reinício o relógio volta para 1970: pede a hora à central
// (via ponte) a cada 30 s até receber um Sync_Time.
void pedirHoraSeNecessario() {
  if (relogioValido()) return;

  JsonDocument docPedido;
  docPedido["command"] = "Need_Time";
  docPedido["id"] = myID;

  String pedidoJSON;
  serializeJson(docPedido, pedidoJSON);
  mesh.sendBroadcast(pedidoJSON);

  Serial.println("Relógio sem hora válida. Pedindo Sync_Time à central...");
}

// Uma linha por agendamento: "dia,hora,minuto,codigo". O arquivo é apagado
// pelo Clear_Memory junto com os códigos, então a sincronização o recria.
void salvarAgendamento(const Agendamento &agenda) {
  File f = LittleFS.open(ARQUIVO_AGENDAMENTOS, "a");
  if (!f) {
    Serial.println("Erro ao salvar agendamento na Flash!");
    return;
  }
  f.printf("%d,%d,%d,%s\n", agenda.diaDaSemana, agenda.hora, agenda.minuto, agenda.nomeCodigo.c_str());
  f.close();
}

void carregarAgendamentos() {
  listaAgendamentos.clear();

  File f = LittleFS.open(ARQUIVO_AGENDAMENTOS, "r");
  if (!f) return;

  while (f.available()) {
    String linha = f.readStringUntil('\n');
    linha.trim();
    if (linha.length() == 0) continue;

    int c1 = linha.indexOf(',');
    int c2 = linha.indexOf(',', c1 + 1);
    int c3 = linha.indexOf(',', c2 + 1);
    if (c1 == -1 || c2 == -1 || c3 == -1) continue;

    Agendamento agenda = {
      (int8_t) linha.substring(0, c1).toInt(),
      (int8_t) linha.substring(c1 + 1, c2).toInt(),
      (int8_t) linha.substring(c2 + 1, c3).toInt(),
      linha.substring(c3 + 1),
      false
    };
    listaAgendamentos.push_back(agenda);
  }
  f.close();

  Serial.printf("%u agendamento(s) carregado(s) da Flash.\n", (unsigned) listaAgendamentos.size());
}

void checarAgendamentos() {
    time_t agora;
    struct tm infoTempo;
    time(&agora);
    localtime_r(&agora, &infoTempo);

    if (infoTempo.tm_year + 1900 < 2000) {
        return; 
    }

    int8_t horaAtual = infoTempo.tm_hour;
    int8_t minutoAtual = infoTempo.tm_min;
    int8_t diaAtual = infoTempo.tm_wday; 

    for (auto &agenda : listaAgendamentos) {
        if (agenda.diaDaSemana == diaAtual && agenda.hora == horaAtual && agenda.minuto == minutoAtual) {
            if (!agenda.jaDisparou) {
                Serial.printf("Hora de disparar! Código: %s\n", agenda.nomeCodigo.c_str());
                dispararCodigoSalvo(agenda.nomeCodigo); 
                agenda.jaDisparou = true; 
            }
        } else {
            agenda.jaDisparou = false; 
        }
    }
}

// =======================================================================
// Ciclo de Vida do Microcontrolador
// =======================================================================
void setup() {
  Serial.begin(115200);

  if (!LittleFS.begin()) {
      Serial.println("Formatando a memória Flash pela primeira vez...");
      LittleFS.format();
      LittleFS.begin();
  }

#ifdef DEBUG_FLASH
  imprimirArquivosFlash();
#endif

  // O nó não tem RTC com bateria: a hora chega como epoch UTC pela malha e
  // precisa ser convertida para o horário de Brasília (UTC-3, sem horário de verão).
  setenv("TZ", FUSO_HORARIO, 1);
  tzset();

  carregarAgendamentos();

  if (LittleFS.exists("/nodeID.txt")) { //[cite: 2]
      File f = LittleFS.open("/nodeID.txt", "r"); //[cite: 2]
      myID = f.readString(); //[cite: 2]
      f.close(); //[cite: 2]
  } else {
      // ID padrão único por placa: com um ID fixo ("CI000"), duas placas novas
      // tinham o mesmo nome e um Change_ID renomeava as duas.
      myID = "CI-" + String(idDaPlaca(), HEX);
      myID.toUpperCase();
  }

  mesh.init(MESH_PREFIX, MESH_PASSWORD, &userScheduler, MESH_PORT);
#if defined(ESP32)
  // O core Arduino 2.x da ESP32 reconecta sozinho no último AP (o pai antigo)
  // sempre que a estação cai, e a painlessMesh 1.5.7 só desliga isso no core 3.
  // Com o pai fora do ar, o nó ficava tentando o mesmo pai para sempre e nunca
  // procurava outro caminho. Quem escolhe o novo pai é a painlessMesh.
  WiFi.setAutoReconnect(false);
#endif
  // A malha tem uma raiz (a ponte): a árvore se organiza em volta dela, e o
  // WiFi.RSSI() de cada nó mede o enlace com o pai (ver docs/REDE.md).
  mesh.setContainsRoot(true);
  mesh.setDebugMsgTypes(0);
  irsend.begin();
  mesh.onReceive(&mensagensRecebidas);

#if defined(ESP32)
  wifi_promiscuous_filter_t filtroPromiscuo = { .filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT };
  esp_wifi_set_promiscuous_filter(&filtroPromiscuo);
  esp_wifi_set_promiscuous_rx_cb(receberDadosWiFi);
  esp_wifi_set_promiscuous(true);
#endif

  userScheduler.addTask(tarefaMetricas);
  tarefaMetricas.enable();

  userScheduler.addTask(tarefaChecagem);
  tarefaChecagem.enable();

  userScheduler.addTask(tarefaPedirHora);
  tarefaPedirHora.enable();
}

void loop() {
  mesh.update();
}