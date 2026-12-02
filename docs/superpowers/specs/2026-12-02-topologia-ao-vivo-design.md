# Topologia da malha ao vivo — design

Data: 2026-12-02 · Branches: `central` (app Qt) e `nos` (firmware da ponte)

## Por que

Para a **apresentação**: a plateia precisa *ver* a malha painlessMesh e ver
ela mudar quando uma placa é desligada (tarefa 3, reorganização da malha).
Hoje a central recebe a topologia da ponte, mas só escreve no log; ninguém
vê nada.

## O que é

1. **Tela nova "Topologia"** na central: desenha a árvore que a
   painlessMesh devolve, com a ponte no topo e cada nó como uma imagem com o
   nome da sala embaixo, ligada por linhas a quem está conectado. Atualiza
   sozinha.
2. **A tela de lista segue a mesma informação**: cada sala mostra se está
   conectada à malha agora; salas novas na malha aparecem sozinhas.

## Objetivos

- A árvore muda na tela sozinha, em poucos segundos, quando uma placa entra
  ou sai da malha, sem ninguém clicar.
- Cada nó aparece com **o nome da sala** (ex.: `CI102`), não com o número
  interno da malha. Se o nome ainda não é conhecido, mostra o número.
- Quando um nó cai, ele **não some de repente**: fica marcado como
  "desconectado" (cinza/vermelho) por uns segundos e depois sai.
- Histórico embaixo da tela com o que aconteceu e **quanto tempo a malha
  levou para se refazer** (ex.: `15:02:10 CI102 desconectou`,
  `15:02:18 CI102 voltou em 8,4 s`).
- Na lista, sala fora da malha fica apagada com o selo "desconectado" e os
  controles (liga/desliga, temperatura) desativados; sala que volta, volta
  ao normal sozinha.

## Não objetivos

- Ping/RTT por nó nesta tela (já existe no terminal do Qt).
- Mover nós, zoom ou arrastar a árvore. A árvore cabe na tela para o tamanho
  da apresentação (até ~10 nós).
- Mudar o firmware dos **nós** (o ESP32 só grava com o botão BOOT). Só a
  ponte muda.

## Anti-objetivos (seria um fracasso mesmo funcionando)

- A tela travar ou piscar a cada atualização (redesenhar tudo do zero com a
  árvore pulando de lugar). Nós que não mudaram ficam parados.
- As consultas de topologia atrapalharem os comandos (liga/desliga, Ack)
  ou a sincronização.
- Um nó desconectado continuar aparecendo como conectado (ou o contrário)
  por mais de ~5 s.

## Restrições

- Só um programa usa a serial da ponte (COM3). Tudo tem que passar pela
  própria central.
- A árvore da painlessMesh só traz `nodeId` (número). Quem sabe o nome de
  cada `nodeId` é a ponte (tabela de rotas da tarefa 1).
- Formatos atuais da ponte (branch `nos`, `src/bridge.cpp`, documentados em
  `docs/REDE.md` daquela branch):
  - pedido `{"command":"Topologia"}` → resposta
    `{"command":"Topologia","t":<millis>,"nos":N,"arvore":{"nodeId":X,"subs":[...]}}`
  - eventos espontâneos: `{"log":"nova_conexao","t":..,"no":<nodeId>}`,
    `{"log":"conexao_perdida","t":..,"no":<nodeId>}`,
    `{"log":"topologia_mudou","t":..,"nos":N}`.
- A central hoje descarta as linhas `{"log":...}` (só `qDebug`) e só registra
  a `Topologia` no log (`src/receivedata.cpp`, `decode_data`).
- Telas são QML num `StackView` (`qml/Main.qml`); a tela de códigos IR
  (`TelaCadastro.qml`) é aberta por um botão no topo da `TelaLista.qml`.

## Abordagens consideradas

1. **Tela ao vivo ligada aos eventos da ponte** — *escolhida*. A cada evento
   da ponte a central pede a topologia na hora; enquanto conectada, também
   pede a cada ~3 s como garantia. Mostra a mudança sozinha e permite medir o
   tempo de reorganização.
2. **Botão "Atualizar"** — mais simples, mas na apresentação seria preciso
   clicar depois de cada mudança, sem efeito visual nem tempo de
   reorganização.
3. **Visualização fora do app** (Python/web lendo a serial) — exige fechar a
   central (uma porta por programa) e fica separado do sistema.

## Como (decidido)

### Ponte (branch `nos`)
- A resposta da `Topologia` passa a levar também os nomes que a ponte
  conhece: `"nomes":{"<nodeId>":"<sala>", ...}` (a tabela de rotas
  invertida). Campo novo; quem não o conhece ignora.
- A ponte passa a aprender o nome também pelas mensagens que o nó já manda
  com o próprio nome: `status_update` e `Need_Time` (campo `id`), além do
  `Resposta_ID`. Ajuda, mas não basta: um nó parado não manda nada sozinho
  (só `status_update` depois de um `Dispatch`, e `Need_Time` só sem hora).
  Por isso a central também pede os IDs sozinha (abaixo).
- `docs/REDE.md` da branch `nos` atualizado com o campo `nomes`.

### Central (branch `central`)
- **Um único lugar guarda o estado da malha** (objeto C++ exposto ao QML),
  usado pelas duas telas:
  - árvore atual, nomes conhecidos (`nodeId` → sala; guarda o último nome
    visto mesmo depois que o nó sai), quais salas estão conectadas agora;
  - histórico de eventos (últimos ~20) com hora local;
  - para cada nó que sumiu da árvore, a hora em que sumiu, para calcular o
    tempo quando ele reaparecer. **Dois textos diferentes** (decisão do
    Thiago, opção "c"):
    - o nó do evento `conexao_perdida` (a placa que caiu/foi desligada):
      `CI102 voltou após 42,0 s fora` — inclui o tempo até alguém religar;
    - os nós que sumiram junto porque estavam pendurados nele, mas
      continuavam ligados: `CI103 reconectada por outro caminho em 6,2 s` —
      este é o tempo de reorganização da tarefa 3. Se o pai novo for
      conhecido, mostrar por onde (`via CI101`).
  - a hora de queda é esquecida depois de ~5 min sem o nó voltar (aí o
    retorno aparece só como "conectou").
- `receivedata` passa a repassar a `Topologia` e os eventos `log` da ponte
  para esse objeto, em vez de só registrar no log.
- **Quando pedir a topologia:** logo ao conectar na porta; a cada evento
  `nova_conexao`/`conexao_perdida`/`topologia_mudou`; e a cada ~3 s enquanto
  a porta estiver aberta (as duas telas dependem disso, não só a de
  topologia).
- **Nomes que faltam:** se a árvore tiver algum `nodeId` sem nome conhecido,
  a central manda `Require_IDs` sozinha, no máximo uma vez a cada ~10 s.
  Também manda ao conectar. Cobre o reinício da ponte e da própria central
  sem ninguém clicar. *(Minha decisão.)*
- **Prazo de ~5 s** dos objetivos conta a partir de quando a **ponte avisa**
  (`conexao_perdida`/topologia nova), não do momento em que a placa foi
  desligada: a painlessMesh leva alguns segundos (~8 s nos testes) para
  perceber a queda, e mudar isso exigiria mexer no firmware dos nós.
  *(Minha decisão.)*
- **Tela "Topologia"** (`qml/TelaTopologia.qml`, aberta por um botão
  "🌐 Topologia" ao lado de "Códigos IR", com botão de voltar como a de
  códigos):
  - árvore de cima para baixo: ponte no topo, filhos embaixo, linhas ligando
    pai e filho; posições calculadas por nível (profundidade = número de
    saltos) e espalhadas pela largura;
  - imagens: ícone da ponte e ícone de nó (ar-condicionado), em SVG nos
    recursos do app; nome da sala embaixo de cada nó e, menor, o número
    (`nodeId`);
  - nó que caiu: fica no lugar, cinza com selo "desconectado", ~5 s, e sai;
    nó que entra aparece com animação curta;
  - topo da tela: "N nós conectados" e há quanto tempo veio a última
    atualização;
  - faixa embaixo com o histórico.
- **Tela de lista**: salas que aparecem na árvore com nome e ainda não estão
  na lista são adicionadas sozinhas. Três estados por sala *(minha decisão)*:
  - **sem informação** (porta fechada ou nenhuma topologia recebida ainda):
    como hoje, sem selo e com controles ativos, para o app continuar usável
    sem a ponte;
  - **conectada** (sala na árvore): normal;
  - **desconectada** (já existe topologia e a sala não está nela, inclusive
    salas importadas do SACI que nunca tiveram placa): apagada, selo
    "desconectado", controles desativados.
  Um `nodeId` na árvore cujo nome ainda não chegou não deixa nenhuma sala
  desconectada por engano: enquanto houver nós sem nome, as salas fora da
  árvore ficam em "sem informação" em vez de "desconectada".

## Fica a critério de quem constrói

- Desenho exato dos ícones, cores, animações e espaçamentos (seguindo o
  visual atual: cartões brancos arredondados, verde `#22c55e`).
- Como desenhar as linhas (Canvas, Shape, retângulos girados).
- Formato interno de como o objeto C++ entrega a árvore ao QML.
- Intervalo exato da consulta periódica (2–5 s) e do tempo que o nó caído
  fica visível (3–8 s).
