# Topologia da malha ao vivo — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Uma tela "Topologia" na central que desenha a árvore da painlessMesh ao vivo (ponte no topo, nós com imagem e nome da sala, quedas e retornos com tempo), e a tela de lista mostrando se cada sala está na malha.

**Architecture:** A ponte passa a mandar `nomes` (nodeId → sala) junto com a `Topologia`. Na central, uma classe C++ pura `EstadoMalha` recebe cada topologia (com o horário injetado), guarda nomes, calcula quem está conectado, fantasmas de quem caiu e o histórico; o `main.cpp` liga a serial a ela (pedidos periódicos e por evento) e a expõe ao QML. As duas telas só leem propriedades dela.

**Tech Stack:** Qt 6.11.1 (MinGW 64), C++17, QML/QtQuick, Qt Test; firmware Arduino/PlatformIO (ESP8266, painlessMesh 1.5.7, ArduinoJson 7).

**Spec:** `docs/superpowers/specs/2026-12-02-topologia-ao-vivo-design.md`

**Onde fica cada parte:**
- Central: worktree `C:\dev\Air_Central_central`, branch `central`.
- Ponte: `C:\dev\Air_Central`, branch `nos` (`src/bridge.cpp`, `docs/REDE.md`).

**Build e testes da central** (Git Bash):
```bash
export PATH="/c/Qt/6.11.1/mingw_64/bin:/c/Qt/Tools/mingw1310_64/bin:/c/Qt/Tools/Ninja:/c/Qt/Tools/CMake_64/bin:$PATH"
B=C:/Users/thiag/AppData/Local/Temp/claude/8693c686a24bf284/2628373f-acea-4875-b77e-7e5ab0661bd7/scratchpad/build_central
cmake -S /c/dev/Air_Central_central -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:/Qt/6.11.1/mingw_64
cmake --build "$B" && "$B/tst_estadomalha.exe"
```

## Global Constraints

- Só a ponte muda no firmware; o firmware dos nós (ESP32) não muda.
- Um único programa usa a serial da ponte: tudo passa pela central.
- Pedir topologia: ao conectar, a cada evento `nova_conexao`/`conexao_perdida`/`topologia_mudou`, e a cada **3000 ms** enquanto a porta estiver aberta.
- `Require_IDs` automático: ao conectar e quando houver nó conectado sem nome, no máximo **1 a cada 10000 ms**.
- Nó que caiu fica visível como "desconectado" por **5000 ms**; a hora da queda é lembrada por **300000 ms** (5 min).
- Histórico: os **20** eventos mais recentes, mais novo primeiro, hora local `HH:mm:ss`.
- Segundos nos textos com 1 casa e vírgula: `8,4`.
- Visual da central: cartões brancos arredondados, verde `#22c55e`.

## Review Focus

1. **Topologia chega com nós ainda sem nome** (logo ao conectar, ou depois que a ponte reiniciou): nenhuma sala da lista pode virar "desconectada" por engano → teste `salasForaFicamSemInfoComNoSemNome` (Task 2).
2. **Porta fechada no meio do uso:** a lista volta para "sem informação" e o pedido periódico não abre popup de erro a cada 3 s → teste `limparVoltaParaSemInfo` (Task 2) e verificação manual (Task 4).
3. **`nodeId` grande** (painlessMesh usa `uint32`, ex.: `3054896521`, maior que `int32`): não pode virar negativo nem perder dígitos → teste `nodeIdGrandeNaoEstoura` (Task 2).
4. **Sala renomeada (`Change_ID`):** o nome novo substitui o antigo para o mesmo nodeId; o nome antigo deixa de contar como conectado → teste `renomearTrocaNomeConectado` (Task 2).
5. **Topologia malformada** (sem `arvore`, `subs` ausente, `nomes` ausente — ponte antiga): não trava, nós sem nome aparecem com o número → teste `topologiaSemNomesUsaNumero` e `topologiaSemArvoreIgnorada` (Task 2).

---

### Task 1: Ponte manda os nomes junto com a topologia

**Files (branch `nos`, `C:\dev\Air_Central`):**
- Modify: `src/bridge.cpp` (`mensagemRecebidaDaMesh`, `imprimirTopologia`)
- Modify: `docs/REDE.md` (tabela "Mensagens novas", resposta da `Topologia`)

**Interfaces:**
- Produces: resposta `{"command":"Topologia","t":<millis>,"nos":N,"arvore":{...},"nomes":{"<nodeId>":"<sala>",...}}`. `nomes` traz todas as entradas de `tabelaRotas` (chave = nodeId em texto decimal). Campo sempre presente (objeto vazio `{}` se não houver).

- [ ] **Step 1:** Extrair a lógica atual de aprendizado do `Resposta_ID` para `void aprenderRota(const String &id, uint32_t from)` (mesma regra: apaga entradas com o mesmo nodeId e grava `tabelaRotas[id] = from`; ignora `id` vazio ou `"null"`).
- [ ] **Step 2:** Em `mensagemRecebidaDaMesh`, chamar `aprenderRota(doc["id"], from)` quando `command` for `Resposta_ID`, `status_update` ou `Need_Time`.
- [ ] **Step 3:** Em `imprimirTopologia`, imprimir `,"nomes":{...}` antes do `}` final, montado a partir de `tabelaRotas` (escapar o nome com ArduinoJson, não à mão).
- [ ] **Step 4:** Atualizar `docs/REDE.md`: linha da resposta `Topologia` com `nomes` e uma frase dizendo que a ponte aprende o nome pelo `Resposta_ID`, `status_update` e `Need_Time`.
- [ ] **Step 5: Build e gravação**

Run: `~/.platformio/penv/Scripts/pio.exe run -e esp_ponte -t upload --upload-port COM3` (confirmar antes com `esptool.py --port COM3 chip_id` que é `ESP8266EX`; a central tem que estar fechada).
Expected: `Hash of data verified.`

- [ ] **Step 6: Verificar na placa** com o nó ESP32 ligado (COM5): resetar a ponte, esperar 20 s, mandar `{"command":"Require_IDs"}`, esperar 2 s, mandar `{"command":"Topologia"}`.
Expected: a resposta contém `"nomes":{"440463933":"CI102"}` (o nome atual do nó). Repetir sem o `Require_IDs` depois de um reset da ponte: `"nomes":{}` até o nó mandar `Need_Time`/`status_update`.

- [ ] **Step 7: Commit** na branch `nos`: `git add src/bridge.cpp docs/REDE.md && git commit -m "Ponte: manda os nomes das salas junto com a Topologia"`

---

### Task 2: `EstadoMalha` — árvore, nomes e estado das salas

**Files (branch `central`):**
- Create: `src/estadomalha.h`, `src/estadomalha.cpp`
- Create: `tests/tst_estadomalha.cpp`
- Modify: `CMakeLists.txt` (adicionar `src/estadomalha.*` ao `SOURCES` do módulo; `find_package(Qt6 REQUIRED COMPONENTS Test)`; `enable_testing()`; `qt_add_executable(tst_estadomalha tests/tst_estadomalha.cpp src/estadomalha.cpp)` ligado a `Qt6::Core Qt6::Test`; `add_test(NAME tst_estadomalha COMMAND tst_estadomalha)`)

**Interfaces:**
- Produces (`class EstadoMalha : public QObject`, só depende de QtCore):
  - `void receberTopologia(const QJsonObject &obj, qint64 agoraMs)` — slot.
  - `void limpar()` — slot (porta fechada): `temTopologia=false`, árvore e fantasmas vazios; nomes e histórico ficam.
  - `void tick(qint64 agoraMs)` — slot (Task 3 usa).
  - `Q_PROPERTY(QVariantList nos READ nos NOTIFY mudou)` — cada item `QVariantMap` com `nodeId` (QString), `nome` (QString; nome da sala, `"Ponte"` para a raiz, ou o próprio nodeId se não conhecido), `pai` (QString, `""` na raiz), `nivel` (int, raiz = 0), `conectado` (bool), `ponte` (bool). Ordem: pré-ordem, filhos ordenados por nodeId numérico crescente.
  - `Q_PROPERTY(bool temTopologia ...)`, `Q_PROPERTY(QStringList salasConectadas ...)` (nomes conhecidos dos nós conectados, sem a ponte), `Q_PROPERTY(bool haNosSemNome ...)` (algum nó conectado, fora a raiz, sem nome), `Q_PROPERTY(int totalConectados ...)` (nós conectados sem contar a ponte), `Q_PROPERTY(qint64 ultimaAtualizacaoMs ...)` — todas `NOTIFY mudou`.
  - Sinais: `void mudou()`, `void salaApareceu(QString nome)` (nó conectado com nome que não estava conectado com esse nome na topologia anterior), `void precisaDeIds()` (há nó conectado sem nome e passaram ≥ 10000 ms desde o último emitido).

- [ ] **Step 1: Escrever os testes** em `tests/tst_estadomalha.cpp` (`QTEST_GUILESS_MAIN`), com um helper `QJsonObject topo(QString json)` que faz `QJsonDocument::fromJson`:
  - `arvoreViraListaEmPreOrdem`: `{"arvore":{"nodeId":1,"subs":[{"nodeId":30,"subs":[{"nodeId":40}]},{"nodeId":20}]},"nomes":{"20":"A","30":"B","40":"C"}}` → `nos` com nodeIds `["1","20","30","40"]`, níveis `[0,1,1,2]`, pais `["","1","1","30"]`, nomes `["Ponte","A","B","C"]`, `ponte` só no primeiro, todos `conectado`.
  - `totalESalasConectadas`: mesma topologia → `totalConectados==3`, `salasConectadas` contém `A`,`B`,`C`, `temTopologia==true`, `haNosSemNome==false`.
  - `topologiaSemNomesUsaNumero`: sem `nomes`, nó `440463933` → `nome=="440463933"`, `haNosSemNome==true`, `salasConectadas` vazio.
  - `salasForaFicamSemInfoComNoSemNome`: `haNosSemNome==true` quando ao menos um nó (fora a raiz) não tem nome, mesmo que outros tenham.
  - `nomesSaoLembrados`: 1ª topologia com `nomes:{"20":"A"}`, 2ª sem `nomes` → nó 20 continua `"A"`.
  - `renomearTrocaNomeConectado`: 1ª com `{"20":"A"}`, 2ª com `{"20":"Z"}` → `salasConectadas==["Z"]`.
  - `nodeIdGrandeNaoEstoura`: nó `3054896521` → `nodeId=="3054896521"`.
  - `topologiaSemArvoreIgnorada`: `{"nos":0}` → `temTopologia` continua como estava e nenhum crash.
  - `limparVoltaParaSemInfo`: depois de uma topologia, `limpar()` → `temTopologia==false`, `nos` vazio, `salasConectadas` vazio; nova topologia sem `nomes` com o nó 20 → nome `"A"` (nomes sobrevivem).
  - `salaApareceuUmaVez`: duas topologias iguais com `{"20":"A"}` → `QSignalSpy(salaApareceu)` com 1 chamada `"A"`; uma 3ª que renomeia para `"Z"` → mais 1 chamada `"Z"`.
  - `precisaDeIdsComLimite`: topologia com nó sem nome em `t=0` → 1 emissão; em `t=5000` → nenhuma nova; em `t=10000` → 2ª emissão; topologia com todos nomeados → nenhuma.
- [ ] **Step 2: Rodar e ver falhar** — `cmake --build "$B"` falha (classe não existe).
- [ ] **Step 3: Implementar `EstadoMalha`** (`receberTopologia`, `limpar`, propriedades, sinais). nodeId lido com `toVariant().toULongLong()` e guardado como `QString`. `tick` vazio por enquanto.
- [ ] **Step 4: Rodar** `"$B/tst_estadomalha.exe"` — Expected: `Totals: N passed, 0 failed`.
- [ ] **Step 5: Commit** `git add CMakeLists.txt src/estadomalha.* tests/tst_estadomalha.cpp && git commit -m "Central: EstadoMalha guarda a árvore, os nomes e as salas conectadas"`

---

### Task 3: `EstadoMalha` — quedas, fantasmas e histórico

**Files:** Modify `src/estadomalha.h`, `src/estadomalha.cpp`, `tests/tst_estadomalha.cpp`

**Interfaces:**
- Consumes: Task 2.
- Produces: `Q_PROPERTY(QVariantList historico READ historico NOTIFY mudou)` — itens `QVariantMap{hora: "HH:mm:ss", texto: QString, tipo: QString}` com `tipo` ∈ `"caiu"`, `"voltou"`, `"conectou"`; mais novo primeiro; no máximo 20. Fantasmas entram em `nos` com `conectado=false`, no `pai`/`nivel` que tinham, até `tick(agora)` com `agora - quedaMs >= 5000`.

**Regras (o algoritmo que os testes fixam):**
- Comparar o conjunto de nodeIds (sem a raiz) da topologia nova com o da anterior. Na primeira topologia depois de criar ou de `limpar()`, não gerar histórico.
- **Sumiu:** guardar `quedaMs`, `paiAntigo`, `nivelAntigo` e o tipo:
  - se o pai antigo **também sumiu** nesta mesma comparação → *pendurado*; texto `"<nome> caiu junto (estava ligada em <nome do pai antigo>)"`;
  - senão → *direta*; texto `"<nome> desconectou"`.
- **Apareceu:** se havia queda lembrada (< 300000 ms):
  - *direta* → `"<nome> voltou após <s> s fora"`;
  - *pendurado* e pai novo ≠ pai antigo → `"<nome> reconectada por outro caminho em <s> s (via <nome do pai novo>)"`;
  - *pendurado* e mesmo pai → `"<nome> reconectada em <s> s (via <nome do pai novo>)"`;
  - sem queda lembrada → `"<nome> conectou"`.
  - A raiz se chama `"Ponte"` nesses textos. Apagar o fantasma e a queda lembrada.
- `<s>` = `QString::number(ms / 1000.0, 'f', 1).replace('.', ',')`.

- [ ] **Step 1: Escrever os testes** (horários injetados):
  - `quedaDiretaEVolta`: t=0 `1→{20}` com `{"20":"A"}`; t=1000 só `1` → histórico[0] `"A desconectou"` tipo `caiu`, e `nos` tem `20` com `conectado=false`; t=43000 `1→{20}` → histórico[0] `"A voltou após 42,0 s fora"` tipo `voltou`, fantasma sumiu.
  - `penduradoReconectaPorOutroCaminho`: t=0 `1→{20→{30}, 40}` nomes `20:A,30:B,40:C`; t=1000 `1→{40}` → histórico contém `"A desconectou"` e `"B caiu junto (estava ligada em A)"`; t=7200 `1→{40→{30}}` → histórico[0] `"B reconectada por outro caminho em 6,2 s (via C)"`.
  - `penduradoVoltaPeloMesmoPai`: igual, mas volta como `1→{20→{30}}` em t=9000 → contém `"B reconectada em 8,0 s (via A)"` e `"A voltou após 8,0 s fora"`.
  - `noNovoConecta`: t=0 `1→{20}`; t=500 `1→{20,50}` nome `50:N` → `"N conectou"`.
  - `primeiraTopologiaSemHistorico`: primeira topologia com 3 nós → `historico` vazio.
  - `fantasmaSomeDepoisDe5s`: após a queda em t=1000, `tick(5999)` → fantasma ainda em `nos`; `tick(6000)` → saiu.
  - `quedaEsquecidaDepoisDe5min`: queda em t=1000, volta em t=301000 → `"A conectou"`.
  - `historicoLimitadoA20`: 25 quedas/voltas → `historico.size()==20`, o primeiro é o mais recente.
  - `horaNoFormato`: `historico[0].hora` casa com `^\d\d:\d\d:\d\d$`.
- [ ] **Step 2: Rodar e ver falhar** — Expected: os testes novos FAIL (histórico vazio).
- [ ] **Step 3: Implementar** as regras acima e `tick`.
- [ ] **Step 4: Rodar** — Expected: todos os testes (Task 2 + 3) passam.
- [ ] **Step 5: Commit** `git commit -am "Central: EstadoMalha registra quedas, retornos e tempo de reorganização"` (incluir o arquivo de teste).

---

### Task 4: Ligar a serial ao `EstadoMalha`

**Files:** Modify `src/receivedata.h`, `src/receivedata.cpp`, `src/senddata.h`, `src/senddata.cpp`, `src/main.cpp`

**Interfaces:**
- Consumes: `EstadoMalha::receberTopologia/limpar/tick`, sinal `precisaDeIds`.
- Produces:
  - `ReceiveData` sinais: `void topologiaRecebida(QJsonObject obj)`, `void logDaMalha(QJsonObject obj)`, `void conexaoMudou(bool aberta)` (emitido em `conectar()` ao abrir com sucesso e ao fechar).
  - `SendData`: `Q_INVOKABLE void request_topologia()` — manda `{"command":"Topologia"}` **só se a porta estiver aberta** (não chama `send_data` com a porta fechada, para não abrir o popup de erro).
  - Contexto QML `estadoMalha` (instância criada no `main.cpp`).

- [ ] **Step 1:** `decode_data`: linhas com `log` continuam no `qDebug` e passam a emitir `logDaMalha(obj)`; `Topologia` passa a emitir `topologiaRecebida(obj)`.
- [ ] **Step 2:** `main.cpp`: criar `EstadoMalha estadoMalha;` e ligar:
  - `topologiaRecebida` → `estadoMalha.receberTopologia(obj, QDateTime::currentMSecsSinceEpoch())`;
  - `logDaMalha` com `log` ∈ {`nova_conexao`,`conexao_perdida`,`topologia_mudou`} → `sendData.request_topologia()`;
  - `conexaoMudou(true)` → `request_topologia()` e `requireEspsId()`; `conexaoMudou(false)` → `estadoMalha.limpar()`;
  - `estadoMalha.precisaDeIds` → `sendData.requireEspsId()`;
  - `QTimer` 3000 ms → `request_topologia()`; `QTimer` 1000 ms → `estadoMalha.tick(QDateTime::currentMSecsSinceEpoch())`;
  - `setContextProperty("estadoMalha", &estadoMalha)`.
- [ ] **Step 3: Build** — `cmake --build "$B"` sem erros; `tst_estadomalha.exe` continua passando.
- [ ] **Step 4: Verificar com as placas** (app rodando com `QT_FORCE_STDERR_LOGGING=1` e stderr num arquivo): conectar na COM3.
  Expected no log: um `{"command":"Topologia"}` a cada ~3 s e a resposta `Topologia` com `nomes`; com a porta **fechada** por 10 s, nenhum popup de erro aparece.
- [ ] **Step 5: Commit** `git commit -am "Central: pede a topologia à ponte e alimenta o EstadoMalha"`

---

### Task 5: Tela "Topologia"

**Files:**
- Create: `qml/TelaTopologia.qml`, `qml/img/ponte.svg`, `qml/img/no_ar.svg`
- Modify: `CMakeLists.txt` (`QML_FILES` + `RESOURCES`), `qml/TelaLista.qml` (botão "🌐 Topologia" depois de "⚙️ Códigos IR", mesmo estilo, `stackView.push("TelaTopologia.qml")`)

**Interfaces:**
- Consumes: `estadoMalha.nos`, `.historico`, `.totalConectados`, `.temTopologia`, `.ultimaAtualizacaoMs`.

- [ ] **Step 1: Ícones SVG** (fundo transparente, ~64×64): `ponte.svg` — placa/roteador com antena; `no_ar.svg` — aparelho de ar-condicionado split. Cores do app.
- [ ] **Step 2: `TelaTopologia.qml`**:
  - topo: botão voltar (`stackView.pop()`), título "Topologia da malha", texto `"<totalConectados> nós conectados · atualizado há <n> s"` (contador por `Timer` de 1 s a partir de `ultimaAtualizacaoMs`); sem topologia: `"Conecte a ponte para ver a malha"`.
  - árvore: posições calculadas em JS a partir de `nos` (y pelo `nivel`; x espalhando as folhas pela largura e centralizando o pai sobre os filhos); `Canvas` desenha as linhas pai→filho e repinta quando `nos` muda; um `Repeater` posiciona cada nó: imagem (`ponte.svg` ou `no_ar.svg`), `nome` em negrito embaixo, `nodeId` menor e cinza.
  - nó com `conectado=false`: opacidade ~0,4 e selo vermelho "desconectado"; nó que entra: animação de escala 0→1 (~250 ms). Posições com `Behavior on x/y` para não pular.
  - faixa inferior: `ListView` do `historico` (hora + texto; `caiu` em vermelho, `voltou` em verde, `conectou` em cinza).
- [ ] **Step 3: Build** sem erros nem avisos de QML no log ao abrir a tela.
- [ ] **Step 4: Verificar com as placas:** abrir a tela → ponte e `CI102` ligados por uma linha. Segurar o ESP32 em reset (RTS na COM5) → em até ~5 s depois do aviso da ponte, `CI102` fica "desconectado" e some; histórico `"CI102 desconectou"`. Soltar → volta com animação e `"CI102 voltou após X s fora"`. Tirar print para o usuário.
- [ ] **Step 5: Commit** `git add qml/TelaTopologia.qml qml/img CMakeLists.txt qml/TelaLista.qml && git commit -m "Central: tela de topologia da malha ao vivo"`

---

### Task 6: Lista acompanha a malha

**Files:** Modify `qml/TelaLista.qml`

**Interfaces:**
- Consumes: `estadoMalha.temTopologia`, `.salasConectadas`, `.haNosSemNome`, sinal `salaApareceu(nome)`.

- [ ] **Step 1:** Extrair o `append` de `onNewDeviceDetected` para `function adicionarSala(nome)` (sem duplicar) e chamar também em `Connections { target: estadoMalha; function onSalaApareceu(nome) }`.
- [ ] **Step 2:** No cartão da sala, `property string estadoMalhaSala`:
  `!estadoMalha.temTopologia ? "sem_info" : (estadoMalha.salasConectadas.indexOf(model.name) >= 0 ? "conectada" : (estadoMalha.haNosSemNome ? "sem_info" : "desconectada"))`.
  `"desconectada"` → cartão com opacidade ~0,5, selo vermelho "desconectado" ao lado do nome, botão liga/desliga e +/− com `enabled: false`. Os outros estados: como hoje.
- [ ] **Step 3: Verificar com as placas:** com a porta fechada, cartões normais. Conectado: `CI102` normal e `Auditório - T03` "desconectado". Segurar o ESP32 em reset → `CI102` fica "desconectado" e os botões não respondem; soltar → volta sozinho. Com a lista vazia (botão 🔄), `CI102` reaparece sozinho em até ~3 s.
- [ ] **Step 4: Commit** `git commit -am "Central: lista mostra quais salas estão na malha"`
