# Rede do Air Central — formato das mensagens (v1)

Caminho de uma mensagem:

```
Central (Qt) --USB serial 115200--> Ponte (ESP8266) --painlessMesh--> Nó da sala (ESP8266) --IR--> ar
```

Cada mensagem é **um JSON numa linha só**, terminado em `\n`. A ponte corta
linhas maiores que 4.096 bytes (`TAMANHO_MAX_LINHA` em `include/bridge.h`) e
o JSON cortado é rejeitado.

## Campos

| Campo     | Significado |
| --------- | ----------- |
| `command` | Tipo da mensagem (`Dispatch`, `Add_Code`, `Ack`, ...). Sempre presente. |
| `id`      | Central → nó: **sala de destino** (o "tópico"). Sem `id` = broadcast, todos recebem. Nas mensagens antigas nó → central (`Resposta_ID`, `status_update`, `Need_Time`), `id` é quem mandou. |
| `de`      | Quem mandou. Usado nas mensagens novas nó → central (`Ack`, `Pong`). |
| `seq`     | Inteiro crescente gerado pela central. O nó devolve o mesmo `seq` na resposta (`Ack` ou `Pong`), e é assim que a central sabe a qual envio a resposta se refere. |

O formato v1 é compatível com o atual: um nó antigo ignora os campos que não
conhece, e mensagens sem `seq` continuam funcionando (só não têm confirmação).

## Regra de envio

- Central → ponte: a ponte lê só `command` e `id` (filtro do ArduinoJson, para
  não carregar o `raw` gigante na RAM). `Require_IR` e `Topologia` são para a
  própria ponte. O resto vai para `encaminharParaMalha(mensagem, id)`.
- Ponte → malha: hoje é sempre `sendBroadcast`. Com a **tarefa 1**, quando o
  `id` estiver na `tabelaRotas`, vai com `sendSingle` só para aquele nó.
- Malha → ponte → central: a ponte imprime na serial tudo o que recebe da
  malha, sem filtro.
- Nó → central: as respostas novas (`Ack`, `Pong`) vão com `sendSingle` para
  quem mandou (a ponte), não por broadcast.

## Mensagens novas

| Mensagem | Direção | Exemplo |
| -------- | ------- | ------- |
| `Ack` | nó → central | `{"command":"Ack","de":"LAB-01","seq":42}` |
| `Ping` | central → nó | `{"command":"Ping","id":"LAB-01","seq":7}` |
| `Pong` | nó → central | `{"command":"Pong","de":"LAB-01","seq":7}` |
| `Topologia` | central → ponte | `{"command":"Topologia"}` |
| `Topologia` | ponte → central | `{"command":"Topologia","t":123456,"nos":5,"arvore":{...},"nomes":{"440463933":"CI102"},"rssi":{"440463933":-61},"snr":{"440463933":24.5}}` |
| `Link_Metrics` | nó → ponte | `{"command":"Link_Metrics","id":"CI102","rssi":-61,"snr":24.5}` |

Na resposta da `Topologia`, `t` é o `millis()` da ponte, `nos` é quantos nós
ela enxerga na malha (sem contar ela mesma) e `arvore` é o
`mesh.subConnectionJson()` da painlessMesh. `nomes` leva nodeId (em texto
decimal) -> nome da sala de tudo o que a ponte já aprendeu (`{}` se nada); ela
aprende o nome pelo `Resposta_ID`, `status_update` e `Need_Time` de cada nó.

## RSSI e SNR do enlace

Cada nó mede o **RSSI** do seu enlace de estação, isto é, do enlace com o nó
"pai" dele na árvore da malha (`WiFi.RSSI()`, em dBm; só com a estação
conectada e entre -100 e -1). Na ESP32 também sai o **SNR** estimado: RSSI do
enlace menos o piso de ruído que o rádio informa nos beacons (modo promíscuo
filtrado para quadros de gerência). A ESP8266 não informa o ruído, então não
manda `snr`.

Para isso valer em toda a árvore, a ponte é a raiz (`setRoot`) e sobe **só como
AP** (`WIFI_AP`): ela nunca entra como estação no AP de um nó. Antes, com
`WIFI_AP_STA`, a ponte sem estação se ligava no AP de um vizinho, e esse vizinho
ficava sem enlace de estação e sem RSSI. Na ESP8266 a ponte aceita até 4 nós
ligados direto nela (`MAX_CONN`); os outros se ligam através deles.

- A cada 10 s o nó manda `Link_Metrics` por `sendSingle` para a ponte (o nodeId
  da ponte é quem repassou a última mensagem da central). O campo `rssi` (e
  `snr`) também vai no `status_update` e no `Pong`.
- A ponte guarda a última medida de cada nodeId e a manda nos campos `rssi` e
  `snr` da `Topologia` (chave = nodeId em texto). Medida com mais de 60 s sai;
  nó que cai é apagado.
- Faixas usadas na central: ≥ -55 excelente, ≥ -67 bom, ≥ -80 fraco, abaixo
  disso limite.

## Eventos da ponte

A ponte imprime sozinha, sem ninguém pedir, uma linha para cada mudança na
malha (o `t` é o `millis()` da ponte):

```
{"log":"nova_conexao","t":120034,"no":2733512345}
{"log":"conexao_perdida","t":180770,"no":2733512345}
{"log":"topologia_mudou","t":180771,"nos":4}
```

A central só mostra essas linhas no `qDebug`. O `tools/console_serial.py`
mostra tudo com a hora de chegada, o que ajuda a medir quanto tempo a malha
leva para se reorganizar (tarefa 3).

## Reorganização quando o pai cai

Quando um nó perde o pai, quem procura um novo caminho é a painlessMesh: ela
busca os APs da malha e liga o nó no de sinal mais forte para o qual ainda não
tem rota. A árvore antiga não é guardada, então depois de uma queda os nós
podem voltar em ramos diferentes.

Na ESP32 o nó desliga a reconexão automática do core Arduino
(`WiFi.setAutoReconnect(false)` no `setup()`). O core 2.x reconecta sozinho no
último AP (o pai antigo) e a painlessMesh 1.5.7 só desliga isso no core 3. Com
o pai fora do ar, o nó ficava tentando o mesmo pai para sempre, as buscas da
malha não rodavam e ele só voltava quando o pai antigo voltava. Testado na
bancada com a ponte, a CI102 e a CI103: sem o pai, a outra placa passa a entrar
sozinha na ponte.

## Onde estão os TODOs

| Tarefa | Arquivo | O que falta |
| ------ | ------- | ----------- |
| 1 — endereçamento e roteamento | `src/bridge.cpp` | Preencher `tabelaRotas` em `mensagemRecebidaDaMesh` com o `Resposta_ID`; usar `sendSingle` em `encaminharParaMalha`. |
| 2 — entrega confiável | `src/node.cpp` | No `Dispatch`: não repetir o IR se o `seq` for igual a `ultimoSeqExecutado`; confirmar com `responderAck`; escrever `responderAck`. |
| 2 — entrega confiável | central, `src/senddata.cpp` (branch `rede/base-central`) | Pendentes, timeout, reenvio e `deliveryFailed` em `send_reliable` e `on_ack`. |
| 3 — medição da malha | `src/node.cpp` | Responder `Pong` ao `Ping`. |
| 3 — medição da malha | `tools/console_serial.py` | `medir_ping`: mandar N pings e calcular o RTT de cada um. |

Procure por `TODO(tarefa N)` no código.

## Console serial

```
pip install pyserial
python tools/console_serial.py COM5
```

Atalhos: `/ids` (pede o ID de todos os nós), `/topologia`, `/ping "SALA" [N]`
e `/sair`. Qualquer outra linha digitada vai para a ponte do jeito que foi
escrita (tem que ser um JSON numa linha). Feche a central antes: só um
programa pode abrir a porta serial por vez.
