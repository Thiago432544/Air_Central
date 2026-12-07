# UI nova da central (barra lateral + modo claro/escuro) — design

Data: 2026-12-06 · Branch: `central` · Quase só QML (+ ajustes mínimos em `main.cpp`, `SaveData` e CMake, listados abaixo)

## Por que

O Thiago vai **apresentar o projeto para professores** e quer mostrar que ele
**funciona ao vivo**. O app funciona, mas o visual é básico (cartões brancos,
verde `#22c55e`, janela 750×550, botões de texto no topo). Ele quer deixar
**mais bonito** e vai **continuar o projeto depois da apresentação**, então a
base tem que ficar organizada para telas novas nascerem no mesmo visual.

## O que é (decidido com o Thiago)

- **Layout com barra lateral** (proposta "C" mostrada no navegador): menu fixo à
  esquerda, conteúdo à direita.
- **Modo claro e escuro** com um seletor ☀/☾. O claro segue a proposta "A"
  (fundo claro, verde de destaque, temperatura grande); o escuro segue a "B"
  (azul-marinho escuro, números grandes, faixa de indicadores).
- **Página "Automações"** nova, com as regras de todas as salas e o formulário
  para adicionar (hoje as regras só existem numa janela por sala).
- **Abordagem 1** (escolhida): estrutura nova com um tema central e peças
  reutilizáveis; a lista de salas e sua lógica saem da tela para um lugar comum.

## Objetivos

- Barra lateral com: **Salas**, **Topologia**, **Automações**, **Códigos IR**;
  embaixo, a **porta** (seletor + Conectar/Desconectar com o estado real) e o
  seletor **☀/☾**.
- **Salas**: faixa de indicadores no topo — salas na malha (`totalConectados` /
  total da lista), quantas estão ligadas, tempo do último comando confirmado
  (`rttMs` do `deliveryConfirmed`, "—" se nenhum ainda); botões "Sincronizar"
  (o ⏱ de hoje) e "Importar SACI"; uma linha/cartão por sala com: ponto de
  estado na malha, nome (editável como hoje → `Change_ID`), status
  Ligado/Desligado, resumo da próxima automação ou "sem automações",
  temperatura grande com −/+, botão liga/desliga, atalho ⏱ para as regras da
  sala.
- **Topologia** e **Códigos IR**: mesmas funções de hoje, no visual novo (sem
  botão "voltar": a barra lateral navega).
- **Automações**: lista de todas as regras (dia, hora, sala, ação/temperatura,
  apagar), agrupada ou filtrável por sala; formulário com sala + dia + hora +
  ação + temperatura; o atalho ⏱ de uma sala abre esta página já filtrada nela.
- **Tema**: abre no **claro** (melhor em projetor); o app **lembra** a última
  escolha entre execuções. *(Minhas decisões.)*
- Todos os avisos atuais continuam: toast verde de "confirmado", popup de erro /
  sem confirmação, barra de progresso da sincronização, selo "desconectado"
  com controles desativados, reversão do botão quando a entrega falha.
- A janela abre grande o bastante para a apresentação (ex.: 1280×800, mínimo
  ~1000×650). *(Minha decisão.)*

## Não objetivos

- Mudar o comportamento: protocolo, `SendData`/`ReceiveData`/`SaveData`/
  `EstadoMalha`, firmware. A lógica testada com as placas fica como está.
- RSSI/SNR na topologia (assunto separado).
- Responsivo para celular; só a janela do PC.

## Anti-objetivos (seria fracasso mesmo funcionando)

- Algo que funcionava deixar de funcionar na apresentação (liga/desliga com
  Ack e reversão, temperatura com debounce, renomear sala, sincronizar,
  importar SACI, ler código IR por sala, automações, topologia ao vivo, selo
  "desconectado", aviso de porta solta).
- Texto ilegível no modo escuro ou no projetor (contraste baixo, cinza claro em
  branco).
- Cores espalhadas pelas telas de novo (uma cor "na mão" fora do tema é bug).

## Restrições

- Qt 6.11 MinGW, QML/QtQuick Controls com estilo **Basic** (`main.cpp` faz
  `QQuickStyle::setStyle("Basic")`); os controles são estilizados à mão.
- Objetos C++ expostos como context properties: `receiveData`, `sendData`,
  `saveData`, `estadoMalha` (não mudam).
- Módulo QML `Central_Ar_Condicionado` em `qt_add_qml_module` (arquivos novos
  entram em `QML_FILES`/`RESOURCES` no `CMakeLists.txt`).
- Lógica hoje dentro de `qml/TelaLista.qml` (748 linhas) que precisa ser
  preservada ao mover: `modeloLista`, `adicionarSala`, `estadoConfirmado` +
  reversão em `onDeliveryFailed`, `onStatusUpdated`, `onNewDeviceDetected`,
  `onSalaApareceu`, `refreshTimer` (limpa + `requireEspsId`), `onAgendamentos_atualizados`
  (SACI), cálculo `estadoMalhaSala` (sem_info/conectada/desconectada),
  `debounceTemp` com guarda `!desconectada`, popup de progresso
  (`syncStarted/Progress/Finished`), ⏱ chamando `sendData.sinc_esp_data(salas)`
  com a regra de salas (conectadas se `temTopologia && !haNosSemNome`, senão
  todas), botão Conectar guiado por `receiveData.onConexaoMudou`.
- O relógio do Windows já pulou nesta máquina; o Qt Creator pode precisar de
  "Recompilar tudo" (não é do design, só do teste).

## Abordagens consideradas

1. **Estrutura nova + tema central** — *escolhida*. `Main.qml` vira a janela com
   barra lateral e troca de páginas; um singleton de tema com as duas paletas;
   peças reutilizáveis (cartão, botão, selo, campo, indicador); a lista de
   salas e sua lógica num objeto comum usado por Salas, Automações e Códigos IR.
   Mexe na organização do QML, mas deixa a base pronta para continuar o projeto.
2. **Repintar cada tela no lugar** — menos mudança agora, mas barra e cores
   duplicadas em cada tela, modo escuro vira caça a cores, e Automações
   precisaria de outra cópia da lista. Descartada pela manutenção.
3. **Estilo Material do Qt** — claro/escuro pronto, mas visual "de Android",
   diferente das propostas escolhidas, e briga com os estilos próprios.
   Descartada.

## Como (decidido)

- **Tema**: um único lugar com as cores, tamanhos de fonte, raios e
  espaçamentos para claro e escuro; propriedade `escuro` que o seletor troca;
  persistida entre execuções. Nenhuma tela usa cor literal.
- **Peças reutilizáveis** no visual das propostas: cartão, botão (primário,
  secundário, ícone), selo/pílula de estado, campo/seletor, indicador da faixa
  do topo, item da barra lateral.
- **Estado das salas** num objeto QML comum (não visual), dono do
  `modeloLista` e de toda a lógica listada em Restrições; as páginas só leem e
  chamam funções dele.
- **Navegação**: barra lateral troca a página visível sem pilha; a página de
  Topologia não precisa de "voltar".
- **Avisos globais** (toast, erro, progresso da sincronização) ficam na janela
  principal, acima de qualquer página.
- **Salas importadas do SACI** e salas sem placa continuam aparecendo (estado
  "sem info"/"desconectada" como hoje).

## Decisões tomadas depois da revisão do documento (minhas, para o Thiago conferir)

- **"Próxima automação" na linha da sala**: a próxima ocorrência a partir do
  relógio do PC, contando a semana inteira (ex.: "próxima: Dom 20:48 · Ligar
  22°"), atualizada a cada minuto; sem regras → "sem automações".
- **Ler todas as regras**: entra um `Q_INVOKABLE QString obter_todas_regras()`
  em `SaveData` que devolve o `agendamentos.json` inteiro (só leitura). Assim a
  página Automações mostra tudo, inclusive regras de salas que não estão na
  lista. `adicionar_regra`/`remover_regra` continuam os mesmos.
- **Renomear sala**: comportamento de hoje — as regras continuam no nome antigo.
  Na página Automações elas aparecem com o nome antigo (marcadas "sala fora da
  lista"), e dá para apagá-las. Mover regras no rename seria mudança de
  comportamento (fora do escopo).
- **Códigos IR**: mesmo comportamento de hoje (seletor "Todas as salas
  (padrão)"/sala + comando, contador, ler, apagar último/todos da sala); muda só
  o visual e a origem da lista de salas (o estado comum).
- **Ciclo de vida**: as páginas são criadas uma vez e ficam vivas (troca só de
  visibilidade); o estado das salas vive na janela principal desde o início do
  app, com seus timers e conexões. Topologia continua lendo o `estadoMalha`.
- **"Na malha X/total"**: total = todas as salas da lista, inclusive SACI/sem
  placa; X = salas da lista que estão em `salasConectadas`.
- **Barra lateral** com largura fixa (~220 px); toast centralizado na área de
  conteúdo; popups centralizados na janela.
- **Tema lembrado**: `Settings` do QtCore; `main.cpp` define nome de
  organização/aplicativo para o arquivo de configuração.

## Fica a critério de quem constrói

- Paletas exatas (seguindo as propostas A e B), ícones (texto/emoji ou SVG
  simples), animações, tamanhos.
- Linha vs. cartão em grade na página Salas (a proposta C usava linhas; a A,
  grade) desde que caiba bem 2–20 salas.
- Como agrupar/filtrar na página Automações.
- Nomes e divisão de arquivos QML.
