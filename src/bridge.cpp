#include "bridge.h"

// Inicialização dos objetos globais
painlessMesh mesh;
IRrecv irrecv(IR_RECV_PIN, CAPTURE_BUFFER_SIZE, TIMEOUT, true);
decode_results results;
bool modoLeituraIR = false;

// Tabela de rotas (tarefa 1): nome da sala ("id" das mensagens) -> nodeId da
// placa na malha. Começa vazia; enquanto um destino não estiver aqui, a ponte
// manda por broadcast, como sempre fez.
std::map<String, uint32_t> tabelaRotas;

// Última medida de enlace de cada nó (nodeId -> RSSI/SNR), vinda das próprias
// mensagens do nó. Sai no campo "rssi"/"snr" da Topologia; medida com mais de
// 60 s não sai (o nó parou de mandar), e nó que cai é apagado.
struct MetricaEnlace {
  int rssi;
  float snr;
  bool temSnr;
  unsigned long em;
};
std::map<uint32_t, MetricaEnlace> metricasPorNo;
const unsigned long VALIDADE_METRICA_MS = 60000;

void registrarMetricas(uint32_t from, JsonDocument &doc) {
  if (!doc["rssi"].is<int>()) return;
  int rssi = doc["rssi"].as<int>();
  if (rssi < -100 || rssi > -1) return;

  MetricaEnlace m;
  m.rssi = rssi;
  m.temSnr = doc["snr"].is<float>() || doc["snr"].is<int>();
  m.snr = m.temSnr ? doc["snr"].as<float>() : 0;
  m.em = millis();
  metricasPorNo[from] = m;
}

// =======================================================================
// MESH -> QT (Via Cabo)
// =======================================================================
// Aprende (ou atualiza) a rota de uma sala: nome da sala -> nodeId.
void aprenderRota(const String &id, uint32_t from) {
  if (id.length() == 0 || id == "null") return;

  // Placa que mudou de nome: apaga entradas antigas com o mesmo nodeId.
  for (auto it = tabelaRotas.begin(); it != tabelaRotas.end();) {
    if (it->second == from) {
      it = tabelaRotas.erase(it);
    } else {
      ++it;
    }
  }

  tabelaRotas[id] = from;
}

void mensagemRecebidaDaMesh(uint32_t from, String &msg) {
  // Tudo o que vem da malha continua indo para a central, sem filtro.
  Serial.println(msg);

  StaticJsonDocument<256> filtro;
  filtro["command"] = true;
  filtro["id"] = true;
  filtro["rssi"] = true;
  filtro["snr"] = true;

  StaticJsonDocument<256> doc;
  DeserializationError erro =
      deserializeJson(doc, msg, DeserializationOption::Filter(filtro));
  if (erro) return;

  // Estas mensagens carregam o nome da sala no campo "id".
  String comando = doc["command"].as<String>();
  if (comando == "Resposta_ID" || comando == "status_update" ||
      comando == "Need_Time" || comando == "Link_Metrics") {
    aprenderRota(doc["id"].as<String>(), from);
  }

  // RSSI/SNR: qualquer mensagem que traga o campo (Link_Metrics periódica,
  // status_update, Pong) atualiza a medida daquele nó. A linha original já foi
  // para a central acima; a medida guardada sai na resposta da Topologia.
  registrarMetricas(from, doc);
}

// =======================================================================
// Envio para a malha: ponto único de saída das mensagens da central
// =======================================================================
// "destino" é o campo "id" da mensagem (a sala de destino). Vazio = broadcast.
void encaminharParaMalha(const String &mensagem, const String &destino) {
   // Sem destino (ex.: Require_IDs, Sync_Time): vai para todos.
  if (destino.length() > 0) {
    auto it = tabelaRotas.find(destino);
    if (it != tabelaRotas.end()) {
      // Sala conhecida: envia só para o nodeId dela.
      if (mesh.sendSingle(it->second, mensagem)) {
        return;
      }
      // Falhou (placa caiu?): esquece a rota e cai no broadcast.
      tabelaRotas.erase(it);
    }
  }
  mesh.sendBroadcast(mensagem);
}

// =======================================================================
// Topologia da malha (usada pela tarefa 3)
// =======================================================================
// Imprime numa linha só:
// {"command":"Topologia","t":<millis>,"nos":N,"arvore":{...},"nomes":{"<nodeId>":"<sala>"},
//  "rssi":{"<nodeId>":<dBm>},"snr":{"<nodeId>":<dB>}}
// "nos" = quantos nós a ponte enxerga (sem contar ela mesma), "arvore" = a
// árvore de conexões que a própria painlessMesh monta e "nomes" = nodeId -> sala
// de tudo o que a tabela de rotas já aprendeu ({} se nada).
void imprimirTopologia() {
  Serial.print("{\"command\":\"Topologia\",\"t\":");
  Serial.print(millis());
  Serial.print(",\"nos\":");
  Serial.print(mesh.getNodeList().size());
  Serial.print(",\"arvore\":");
  Serial.print(mesh.subConnectionJson());

  JsonDocument nomes;
  JsonObject obj = nomes.to<JsonObject>();
  for (const auto &par : tabelaRotas) {
    obj[String(par.second)] = par.first;
  }
  Serial.print(",\"nomes\":");
  serializeJson(nomes, Serial);

  // "rssi"/"snr": nodeId -> última medida do enlace do nó com o pai dele.
  // Medida velha (o nó parou de mandar) sai da tabela aqui mesmo.
  JsonDocument rssi;
  JsonObject objRssi = rssi.to<JsonObject>();
  JsonDocument snr;
  JsonObject objSnr = snr.to<JsonObject>();
  const unsigned long agora = millis();
  for (auto it = metricasPorNo.begin(); it != metricasPorNo.end();) {
    if (agora - it->second.em > VALIDADE_METRICA_MS) {
      it = metricasPorNo.erase(it);
      continue;
    }
    objRssi[String(it->first)] = it->second.rssi;
    if (it->second.temSnr) {
      objSnr[String(it->first)] = roundf(it->second.snr * 10) / 10;
    }
    ++it;
  }
  Serial.print(",\"rssi\":");
  serializeJson(rssi, Serial);
  Serial.print(",\"snr\":");
  serializeJson(snr, Serial);
  Serial.println("}");
}

// =======================================================================
// QT -> MESH ou BRIDGE
// =======================================================================
// Leitura não bloqueante: readStringUntil() esperava até 1 s quando a linha
// chegava incompleta, e nesse tempo o mesh.update() não rodava.
String bufferSerial;

void mensagemRecebidaDoQt() {
  while (Serial.available()) {
    char c = (char) Serial.read();

    if (c != '\n') {
      if (bufferSerial.length() < TAMANHO_MAX_LINHA) {
        bufferSerial += c;
      }
      continue;
    }

    String mensagemQt = bufferSerial;
    bufferSerial = "";
    mensagemQt.trim();

    if (mensagemQt.length() > 0) {
      // CORREÇÃO: Filtro estático para decodificar apenas "command" e "id"
      // Evita carregar o array "raw" gigante na memória RAM da Bridge!
      StaticJsonDocument<256> filter;
      filter["command"] = true;
      filter["id"] = true;

      StaticJsonDocument<256> doc;
      DeserializationError error = deserializeJson(doc, mensagemQt, DeserializationOption::Filter(filter));
      
      if (!error) {
        String command = doc["command"].as<String>();
        if (command == "Require_IR") {
          modoLeituraIR = true;
          irrecv.enableIRIn();
          Serial.println("{\"log\":\"Aguardando sinal IR...\"}");
        }
        else if (command == "Topologia") {
          // Pedido da central para a própria ponte: não vai para a malha.
          imprimirTopologia();
        }
        else {
          // Repassa o JSON completo intacto para a rede Mesh
          encaminharParaMalha(mensagemQt, doc["id"] | "");
        }
      } else {
        Serial.printf("{\"log\":\"Erro decodificacao Bridge: %s\"}\n", error.c_str());
      }
    }
  }
}

// =======================================================================
// Leitura do Infravermelho (APENAS RAW)
// =======================================================================
void checarReceptorIR() {
  if (modoLeituraIR) {
    if (irrecv.decode(&results)) {
      
      String rawString = "";
      uint16_t count = results.rawlen - 1;

      for (uint16_t i = 1; i <= count; i++) {
        rawString += String(results.rawbuf[i] * RAWTICK);
        if (i < count) rawString += ",";
        yield(); // Evita crash no ESP8266 durante loops longos
      }

      DynamicJsonDocument docResposta(2048); 
      docResposta["command"] = "new_code";
      docResposta["type"] = "RAW";
      docResposta["code"] = rawString;
      docResposta["size"] = count;

      String respostaJSON;
      serializeJson(docResposta, respostaJSON);
      
      Serial.println(respostaJSON);

      modoLeituraIR = false;
      irrecv.disableIRIn();
      irrecv.resume();
    }
  }
}

// =======================================================================
// Ciclo de Vida do Microcontrolador
// =======================================================================
void setup() {
  // CORREÇÃO: Buffer serial aumentado para receber strings longas do Qt
  Serial.setRxBufferSize(4096);
  Serial.begin(115200);
  delay(1000);
  
  mesh.setDebugMsgTypes(0);
  // Só AP (WIFI_AP): a ponte nunca entra como estação no AP de um nó. Com
  // WIFI_AP_STA, quando ela ficava sem estação a painlessMesh a ligava no AP de
  // um vizinho, e esse vizinho ficava sem enlace de estação (sem WiFi.RSSI()).
  mesh.init(MESH_PREFIX, MESH_PASSWORD, MESH_PORT, WIFI_AP);
  // A ponte é a raiz da árvore: os nós se ligam "subindo" em direção a ela, e o
  // enlace de estação de cada nó (o do WiFi.RSSI()) é sempre o enlace com o pai.
  mesh.setRoot(true);
  mesh.setContainsRoot(true);
  mesh.onReceive(&mensagemRecebidaDaMesh);

  // Eventos da malha, impressos como linhas {"log":...} para a central e
  // para tools/console_serial.py. Servem para medir a reorganização (tarefa 3).
  mesh.onNewConnection([](uint32_t nodeId) {
    Serial.printf("{\"log\":\"nova_conexao\",\"t\":%lu,\"no\":%u}\n", millis(), nodeId);
  });
  mesh.onDroppedConnection([](uint32_t nodeId) {
    Serial.printf("{\"log\":\"conexao_perdida\",\"t\":%lu,\"no\":%u}\n", millis(), nodeId);
    metricasPorNo.erase(nodeId);
  });
  mesh.onChangedConnections([]() {
    Serial.printf("{\"log\":\"topologia_mudou\",\"t\":%lu,\"nos\":%u}\n", millis(), mesh.getNodeList().size());
  });
}

void loop() {
  mesh.update();            
  mensagemRecebidaDoQt();    
  checarReceptorIR();        
}