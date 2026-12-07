pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)
import "logica.js" as Logica

// Página "Topologia": desenha ao vivo a árvore da malha painlessMesh que a ponte
// devolve (estadoMalha.nos), com a ponte no topo, e o histórico embaixo.
//
// Para não piscar a cada topologia (chega a cada ~3 s mesmo sem mudança), os
// nós ficam num ListModel sincronizado por nodeId: linhas existentes só têm os
// campos que mudaram atualizados, nós novos são acrescentados (e só eles fazem
// a animação de entrada) e nós que sumiram saem com um fade curto.
Item {
    id: pagina

    // Fonte dos dados: o objeto C++ exposto como "estadoMalha". Fica numa
    // propriedade para a página poder ser carregada com dados de teste.
    property var estado: (typeof estadoMalha !== "undefined") ? estadoMalha : null

    // Porta serial aberta (vem da barra lateral): muda o texto do estado vazio.
    property bool portaAberta: false
    // Já chegou topologia alguma vez: sem dados com a porta aberta passa a ser "queda".
    property bool jaTeveTopologia: false

    readonly property bool temTopologia: estado ? estado.temTopologia : false
    onTemTopologiaChanged: if (temTopologia) jaTeveTopologia = true
    readonly property int totalConectados: estado ? estado.totalConectados : 0
    readonly property double ultimaAtualizacaoMs: estado ? estado.ultimaAtualizacaoMs : 0

    // Relógio da página, para o "atualizado há N s".
    property double agoraMs: Date.now()
    readonly property int segundosDesdeAtualizacao:
        Math.max(0, Math.floor((agoraMs - ultimaAtualizacaoMs) / 1000))

    // A ponte para de responder: mais de 6 s sem topologia (2 consultas perdidas).
    readonly property bool semResposta: segundosDesdeAtualizacao > 6

    // Tamanho (largura) do cartão de cada nó; o layout reduz quando há muitos.
    property real tamNo: 130

    // Margem acima da primeira linha, para o selo "desconectado" caber.
    readonly property real topoArvore: 16

    // Algum nó tem RSSI (ponte com firmware v1.1): os cartões ganham a linha
    // "−61 dBm" e aparece a legenda das faixas. Sem nenhum, fica tudo como antes.
    property bool temRssiNaMalha: false
    // Algum nó (ESP32) mandou SNR: os cartões ganham a linha "SNR 24 dB",
    // pequena, sem cor e sem legenda.
    property bool temSnrNaMalha: false

    // Cor de cada faixa do RSSI (Logica.faixaRssi); "" (sem valor) usa a cor
    // de hoje das linhas conectadas.
    function corFaixa(faixa) {
        if (faixa === "excelente") return Tema.sinalExcelente
        if (faixa === "bom") return Tema.sinalBom
        if (faixa === "fraco") return Tema.sinalFraco
        if (faixa === "limite") return Tema.sinalLimite
        return Tema.destaque
    }

    Timer {
        interval: 1000
        repeat: true
        running: pagina.visible && pagina.temTopologia
        triggeredOnStart: true
        onTriggered: pagina.agoraMs = Date.now()
    }

    Connections {
        target: pagina.estado
        ignoreUnknownSignals: true
        function onMudou() { pagina.sincronizar() }
    }

    onEstadoChanged: sincronizar()
    Component.onCompleted: sincronizar()

    // ------------------------------------------------------------------
    // Layout da árvore (JS puro)
    // ------------------------------------------------------------------

    // Medidas do cartão em função da largura "tam" (usadas pelo layout e pelo
    // delegate, para o conteúdo sempre caber no cartão). Cartão estreito
    // (árvore muito larga/funda ou janela pequena) esconde o nodeId.
    // Com as linhas de sinal o ícone encolhe um pouco, para sobrar altura ao texto.
    function tamIcone(tam) { return Math.round(tam * ((temRssiNaMalha || temSnrNaMalha) ? 0.4 : 0.48)) }
    function fonteNome(tam) { return Math.max(10, Math.round(tam * 0.12)) }
    function fonteId(tam) { return Math.max(9, Math.round(tam * 0.085)) }
    function mostraId(tam) { return tam >= 80 }
    // O "−61 dBm" nunca fica menor que o nodeId.
    function fonteRssi(tam) { return Math.max(10, Math.round(tam * 0.1)) }
    function espacoCartao(tam) { return Math.round(tam * 0.02) }
    function alturaCartao(tam) {
        var h = tamIcone(tam) + Math.ceil(fonteNome(tam) * 1.4)
                + 2 * Math.max(6, Math.round(tam * 0.07))
        if (temRssiNaMalha)
            h += Math.ceil(fonteRssi(tam) * 1.4) + espacoCartao(tam)
        if (temSnrNaMalha)
            h += Math.ceil(fonteId(tam) * 1.4) + espacoCartao(tam)
        if (mostraId(tam))
            h += Math.ceil(fonteId(tam) * 1.4) + 2 * espacoCartao(tam)
        else
            h += espacoCartao(tam)
        return h
    }

    // Calcula o centro (cx, cy) de cada nó dentro de uma área largura×altura.
    // y vem da profundidade na árvore (= nivel); as folhas são espalhadas em
    // faixas iguais pela largura e cada pai fica centralizado sobre os filhos.
    function calcularLayout(lista, largura, altura) {
        var porId = {}
        var i
        for (i = 0; i < lista.length; ++i)
            porId[lista[i].nodeId] = lista[i]

        // Filhos de cada nó, por nodeId crescente (a mesma ordem do C++). Um
        // fantasma vem no fim da lista, depois da subárvore do pai; ordenando
        // aqui, ele continua na mesma posição entre os irmãos ("fica no lugar").
        var filhosNaLista = {}
        var raizes = []
        for (i = 0; i < lista.length; ++i) {
            var n = lista[i]
            if (n.pai !== "" && n.pai !== n.nodeId && porId[n.pai] !== undefined) {
                if (!filhosNaLista[n.pai]) filhosNaLista[n.pai] = []
                filhosNaLista[n.pai].push(n.nodeId)
            } else {
                raizes.push(n.nodeId)
            }
        }
        function porNodeId(a, b) {
            var na = Number(a), nb = Number(b)
            if (!isNaN(na) && !isNaN(nb) && na !== nb) return na - nb
            return a < b ? -1 : (a > b ? 1 : 0)
        }
        for (var pai in filhosNaLista)
            filhosNaLista[pai].sort(porNodeId)

        // Percorre a partir das raízes, guardando profundidade e nº de folhas.
        var filhos = {}, folhas = {}, prof = {}, visto = {}
        var maxProf = 0
        function medir(id, d) {
            visto[id] = true
            prof[id] = d
            if (d > maxProf) maxProf = d
            filhos[id] = []
            var total = 0
            var fs = filhosNaLista[id] || []
            for (var k = 0; k < fs.length; ++k) {
                if (visto[fs[k]]) continue      // proteção contra ciclo
                filhos[id].push(fs[k])
                total += medir(fs[k], d + 1)
            }
            folhas[id] = Math.max(1, total)
            return folhas[id]
        }
        function profInicial(id) {
            // Raiz de verdade fica no nível 0; um nó órfão (pai fora da lista)
            // fica na linha em que estava.
            var no = porId[id]
            return no.pai === "" ? 0 : Math.max(0, no.nivel | 0)
        }

        var totalFolhas = 0
        for (i = 0; i < raizes.length; ++i)
            totalFolhas += medir(raizes[i], profInicial(raizes[i]))
        // Nós que ficaram de fora (só num ciclo) entram como raízes também.
        for (i = 0; i < lista.length; ++i) {
            var id = lista[i].nodeId
            if (!visto[id]) {
                raizes.push(id)
                totalFolhas += medir(id, profInicial(id))
            }
        }

        var resultado = { pos: {}, tam: 130 }
        if (totalFolhas === 0 || largura <= 0 || altura <= 0)
            return resultado

        // Faixa de cada folha (no máximo 220 px, para a árvore não ficar
        // espalhada demais com poucos nós) e altura de cada nível.
        var faixa = Math.min(220, largura / totalFolhas)
        var niveis = maxProf + 1
        var passoY = Math.min(175, (altura - pagina.topoArvore) / niveis)
        // Cartão: até 130 px, cabendo na faixa e deixando 22–34 px entre
        // níveis para as linhas.
        var vao = Math.min(34, Math.max(22, passoY * 0.25))
        var tam = Math.max(44, Math.floor(Math.min(130, faixa - 14)))
        while (tam > 44 && alturaCartao(tam) > passoY - vao)
            tam -= 1
        var hCartao = alturaCartao(tam)

        var x0 = (largura - faixa * totalFolhas) / 2
        var cursor = 0
        function posicionar(id) {
            var fs = filhos[id]
            var cx
            if (fs.length === 0) {
                cx = x0 + (cursor + 0.5) * faixa
                cursor += 1
            } else {
                for (var k = 0; k < fs.length; ++k)
                    posicionar(fs[k])
                cx = (resultado.pos[fs[0]].cx + resultado.pos[fs[fs.length - 1]].cx) / 2
            }
            resultado.pos[id] = {
                cx: Math.round(cx),
                cy: Math.round(pagina.topoArvore + prof[id] * passoY + hCartao / 2)
            }
        }
        for (i = 0; i < raizes.length; ++i)
            posicionar(raizes[i])

        resultado.tam = tam
        return resultado
    }

    function listaAtual() {
        if (!estado || !estado.temTopologia || !estado.nos)
            return []
        return estado.nos
    }

    function indiceNo(nodeId) {
        for (var i = 0; i < modeloNos.count; ++i)
            if (modeloNos.get(i).nodeId === nodeId)
                return i
        return -1
    }

    // Leva o ListModel até a lista atual sem recriar os nós que já existem.
    function sincronizar() {
        agoraMs = Date.now()
        sincronizarHistorico()

        // Sem tamanho ainda (página sendo criada): espera o onWidthChanged, para
        // os nós não nascerem no canto e voarem para o lugar.
        if (areaArvore.width <= 0 || areaArvore.height <= 0)
            return

        var lista = listaAtual()
        // Antes do layout: as linhas de RSSI/SNR mudam a altura dos cartões.
        var algumRssi = false, algumSnr = false
        for (var r = 0; r < lista.length; ++r) {
            if (lista[r].temRssi === true) algumRssi = true
            if (lista[r].temSnr === true) algumSnr = true
        }
        temRssiNaMalha = algumRssi
        temSnrNaMalha = algumSnr
        var layout = calcularLayout(lista, areaArvore.width, areaArvore.height)
        if (lista.length > 0)
            tamNo = layout.tam

        var presentes = {}
        for (var i = 0; i < lista.length; ++i) {
            var n = lista[i]
            var p = layout.pos[n.nodeId] || { cx: 0, cy: 0 }
            var dados = {
                nodeId: String(n.nodeId),
                nome: (n.nome && n.nome !== "") ? String(n.nome) : String(n.nodeId),
                pai: n.pai ? String(n.pai) : "",
                ponte: n.ponte === true,
                conectado: n.conectado === true,
                temRssi: n.temRssi === true,
                rssi: n.temRssi === true ? Math.round(Number(n.rssi)) : 0,
                temSnr: n.temSnr === true,
                snr: n.temSnr === true ? Math.round(Number(n.snr)) : 0,
                cx: p.cx,
                cy: p.cy,
                saindo: false
            }
            presentes[dados.nodeId] = true

            var idx = indiceNo(dados.nodeId)
            if (idx < 0) {
                modeloNos.append(dados)
            } else {
                var atual = modeloNos.get(idx)
                for (var campo in dados) {
                    if (atual[campo] !== dados[campo])
                        modeloNos.setProperty(idx, campo, dados[campo])
                }
            }
        }

        // Quem sumiu da lista sai com fade e é removido depois.
        var marcou = false
        for (var j = modeloNos.count - 1; j >= 0; --j) {
            var linha = modeloNos.get(j)
            if (!presentes[linha.nodeId] && !linha.saindo) {
                modeloNos.setProperty(j, "saindo", true)
                marcou = true
            }
        }
        if (marcou)
            timerRemocao.restart()

        linhas.requestPaint()
    }

    // Histórico (casado por "seq", crescente): insere só os eventos novos no topo (mais novo primeiro),
    // para a lista não ser refeita a cada topologia.
    function chaveEvento(e) { return String(e.seq) }

    function sincronizarHistorico() {
        var h = (estado && estado.historico) ? estado.historico : []
        var k = -1
        if (modeloHistorico.count > 0) {
            var primeiro = chaveEvento(modeloHistorico.get(0))
            for (var i = 0; i < h.length; ++i) {
                if (chaveEvento(h[i]) === primeiro) { k = i; break }
            }
            // Confere se o resto bate; se não, refaz tudo.
            if (k >= 0) {
                var n = Math.min(modeloHistorico.count, h.length - k)
                for (var j = 1; j < n; ++j) {
                    if (chaveEvento(h[k + j]) !== chaveEvento(modeloHistorico.get(j))) { k = -1; break }
                }
            }
        }
        var e
        if (k < 0) {
            modeloHistorico.clear()
            for (var a = 0; a < h.length; ++a) {
                e = h[a]
                modeloHistorico.append({ seq: Number(e.seq), hora: String(e.hora), texto: String(e.texto), tipo: String(e.tipo) })
            }
            return
        }
        for (var b = k - 1; b >= 0; --b) {
            e = h[b]
            modeloHistorico.insert(0, { seq: Number(e.seq), hora: String(e.hora), texto: String(e.texto), tipo: String(e.tipo) })
        }
        while (modeloHistorico.count > h.length)
            modeloHistorico.remove(modeloHistorico.count - 1)
    }

    // Cor da bolinha do evento e do texto (o texto usa o tom "forte", que lê
    // melhor sobre a superfície nos dois temas).
    function corEvento(tipo) {
        if (tipo === "caiu") return Tema.perigo
        if (tipo === "voltou") return Tema.destaque
        return Tema.textoSuave
    }
    function corTextoEvento(tipo) {
        if (tipo === "caiu") return Tema.perigo
        if (tipo === "voltou") return Tema.destaqueForte
        return Tema.textoSuave
    }

    ListModel { id: modeloNos }
    ListModel { id: modeloHistorico }

    Timer {
        id: timerRemocao
        interval: 350
        onTriggered: {
            for (var i = modeloNos.count - 1; i >= 0; --i) {
                if (modeloNos.get(i).saindo)
                    modeloNos.remove(i)
            }
            linhas.requestPaint()
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: Tema.espaco

        // ------------------------------------------------------------------
        // Cabeçalho
        // ------------------------------------------------------------------
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            ColumnLayout {
                Layout.fillWidth: true
                spacing: 2

                Text {
                    Layout.fillWidth: true
                    text: "Topologia"
                    color: Tema.texto
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fonteTitulo
                    font.weight: Font.Bold
                    elide: Text.ElideRight
                    Accessible.role: Accessible.Heading
                }
                Text {
                    Layout.fillWidth: true
                    text: pagina.temTopologia
                          ? pagina.totalConectados + (pagina.totalConectados === 1 ? " nó conectado" : " nós conectados")
                            + " · atualizado há " + pagina.segundosDesdeAtualizacao + " s"
                          : (pagina.portaAberta
                             ? (pagina.jaTeveTopologia ? "A ponte não respondeu nos últimos 10 s"
                                                       : "Esperando a ponte responder…")
                             : "Sem dados da malha ainda")
                    color: Tema.textoSuave
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fonteBase
                    elide: Text.ElideRight
                }
            }

            // Legenda das faixas do RSSI (só quando algum nó tem valor).
            Row {
                id: legendaRssi
                visible: pagina.temTopologia && pagina.temRssiNaMalha
                Layout.alignment: Qt.AlignVCenter
                spacing: 14

                Accessible.role: Accessible.StaticText
                Accessible.name: "Legenda do sinal: excelente a partir de −55 dBm, bom a partir de −67, "
                                 + "fraco a partir de −80, limite abaixo de −80"

                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: "Sinal (dBm)"
                    color: Tema.textoSuave
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fonteBase - 1
                    font.weight: Font.DemiBold
                }

                Repeater {
                    model: [
                        { faixa: "excelente", limite: "≥ −55" },
                        { faixa: "bom", limite: "≥ −67" },
                        { faixa: "fraco", limite: "≥ −80" },
                        { faixa: "limite", limite: "< −80" }
                    ]
                    delegate: Row {
                        id: itemLegenda
                        required property var modelData
                        anchors.verticalCenter: parent ? parent.verticalCenter : undefined
                        spacing: 6

                        Rectangle {
                            anchors.verticalCenter: parent.verticalCenter
                            width: 18
                            height: 4
                            radius: 2
                            color: pagina.corFaixa(itemLegenda.modelData.faixa)
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: itemLegenda.modelData.faixa
                            color: Tema.texto
                            font.family: Tema.fonte
                            font.pixelSize: Tema.fonteBase - 1
                        }
                        Text {
                            anchors.verticalCenter: parent.verticalCenter
                            text: itemLegenda.modelData.limite
                            color: Tema.textoSuave
                            font.family: Tema.fonte
                            font.pixelSize: Tema.fonteBase - 1
                        }
                    }
                }
            }

            // Selo "ao vivo" / "sem resposta"
            Selo {
                visible: pagina.temTopologia
                Layout.alignment: Qt.AlignVCenter
                texto: pagina.semResposta ? "sem resposta" : "ao vivo"
                tipo: pagina.semResposta ? "neutro" : "sucesso"
            }
        }

        // ------------------------------------------------------------------
        // Árvore
        // ------------------------------------------------------------------
        Cartao {
            id: cartaoArvore
            Layout.fillWidth: true
            Layout.fillHeight: true

            Item {
                id: areaArvore
                anchors.fill: parent
                anchors.margins: Tema.espaco

                // Tamanho mudou: recalcula (sincronizar só mexe no que mudou).
                onWidthChanged: pagina.sincronizar()
                onHeightChanged: pagina.sincronizar()

                // Linhas pai → filho. Lê a posição atual de cada cartão, então
                // acompanha as animações de posição, entrada e saída.
                Canvas {
                    id: linhas
                    anchors.fill: parent

                    // Cores do tema. O Canvas não se repinta sozinho quando uma
                    // cor muda: trocar o tema (claro/escuro) pede a repintura.
                    readonly property color corConectado: Tema.destaque
                    readonly property color corDesconectado: Tema.perigo
                    readonly property color corExcelente: Tema.sinalExcelente
                    readonly property color corBom: Tema.sinalBom
                    readonly property color corFraco: Tema.sinalFraco
                    readonly property color corLimite: Tema.sinalLimite
                    onCorConectadoChanged: requestPaint()
                    onCorDesconectadoChanged: requestPaint()
                    onCorExcelenteChanged: requestPaint()
                    onCorBomChanged: requestPaint()
                    onCorFracoChanged: requestPaint()
                    onCorLimiteChanged: requestPaint()
                    readonly property color corSemMedida: Tema.sinalSemMedida
                    onCorSemMedidaChanged: requestPaint()
                    // Chegou/sumiu o primeiro RSSI: as linhas sem medida trocam de cor.
                    readonly property bool haRssi: pagina.temRssiNaMalha
                    onHaRssiChanged: requestPaint()

                    // Enlace conectado (Logica.tipoEnlace): cor da faixa do RSSI do
                    // filho (o valor descreve o enlace dele com o pai); sem medida,
                    // cinza se outros nós têm RSSI, ou a cor de antes se nenhum tem.
                    function corEnlace(tipo) {
                        if (tipo === "excelente") return corExcelente
                        if (tipo === "bom") return corBom
                        if (tipo === "fraco") return corFraco
                        if (tipo === "limite") return corLimite
                        if (tipo === "semMedida") return corSemMedida
                        return corConectado
                    }

                    // Os itens do Repeater são os delegates abaixo (têm nodeId, pai,
                    // conectado), mas o qmllint só os conhece como Item.
                    // qmllint disable missing-property
                    onPaint: {
                        var ctx = getContext("2d")
                        ctx.reset()

                        var itens = {}
                        var i, it
                        for (i = 0; i < repNos.count; ++i) {
                            it = repNos.itemAt(i)
                            if (it) itens[it.nodeId] = it
                        }

                        ctx.lineCap = "round"
                        for (i = 0; i < repNos.count; ++i) {
                            var filho = repNos.itemAt(i)
                            if (!filho || filho.pai === "") continue
                            var pai = itens[filho.pai]
                            if (!pai) continue

                            var x1 = pai.x + pai.width / 2
                            var y1 = pai.y + pai.height / 2 + (pai.height / 2) * pai.scale
                            var x2 = filho.x + filho.width / 2
                            var y2 = filho.y + filho.height / 2 - (filho.height / 2) * filho.scale
                            var meioY = (y1 + y2) / 2

                            var alfa = Math.min(pai.opacity, filho.opacity) * Math.min(1, filho.scale)
                            if (alfa <= 0.01) continue

                            var tipo = Logica.tipoEnlace(filho.temRssi ? filho.rssi : 0, linhas.haRssi)
                            var medido = tipo !== "semMedida" && tipo !== "padrao"

                            ctx.save()
                            ctx.globalAlpha = filho.conectado ? alfa : alfa * 0.55
                            ctx.strokeStyle = filho.conectado ? linhas.corEnlace(tipo) : linhas.corDesconectado
                            ctx.lineWidth = !filho.conectado ? 2 : (medido ? 4 : 3)
                            if (!filho.conectado)
                                ctx.setLineDash([6, 5])
                            ctx.beginPath()
                            ctx.moveTo(x1, y1)
                            ctx.bezierCurveTo(x1, meioY, x2, meioY, x2, y2)
                            ctx.stroke()
                            ctx.restore()
                        }
                    }
                    // qmllint enable missing-property
                }

                Repeater {
                    id: repNos
                    model: modeloNos

                    onItemAdded: linhas.requestPaint()
                    onItemRemoved: linhas.requestPaint()

                    delegate: Item {
                        id: noItem

                        required property string nodeId
                        required property string nome
                        required property string pai
                        required property bool ponte
                        required property bool conectado
                        required property bool temRssi
                        required property int rssi
                        required property bool temSnr
                        required property int snr
                        required property real cx
                        required property real cy
                        required property bool saindo

                        // "" sem valor (ou nó desconectado / ponte).
                        readonly property string faixa: temRssi ? Logica.faixaRssi(rssi) : ""

                        width: pagina.tamNo
                        height: pagina.alturaCartao(pagina.tamNo)
                        x: cx - width / 2
                        y: cy - height / 2

                        Behavior on x { NumberAnimation { duration: 600; easing.type: Easing.InOutCubic } }
                        Behavior on y { NumberAnimation { duration: 600; easing.type: Easing.InOutCubic } }

                        // Entrada: escala 0 → 1, só quando o nó aparece pela primeira vez.
                        scale: 0
                        Component.onCompleted: animEntrada.start()
                        NumberAnimation {
                            id: animEntrada
                            target: noItem
                            property: "scale"
                            from: 0; to: 1
                            duration: 250
                            easing.type: Easing.OutBack
                        }

                        // Saída: some com fade antes de ser removido do modelo.
                        opacity: saindo ? 0 : 1
                        Behavior on opacity { NumberAnimation { duration: 300 } }

                        onXChanged: linhas.requestPaint()
                        onYChanged: linhas.requestPaint()
                        onScaleChanged: linhas.requestPaint()
                        onOpacityChanged: linhas.requestPaint()
                        onConectadoChanged: linhas.requestPaint()
                        onPaiChanged: linhas.requestPaint()
                        onTemRssiChanged: linhas.requestPaint()
                        onRssiChanged: linhas.requestPaint()

                        Accessible.role: Accessible.StaticText
                        Accessible.name: (noItem.ponte ? "Ponte " : "Nó ") + noItem.nome
                                         + (noItem.conectado ? "" : ", desconectado")
                                         + (noItem.faixa !== ""
                                            ? ", sinal " + Logica.textoRssi(noItem.rssi) + ", " + noItem.faixa : "")
                                         + (noItem.temSnr ? ", " + Logica.textoSnr(noItem.snr) : "")

                        Rectangle {
                            id: cartao
                            anchors.fill: parent
                            radius: Tema.raio
                            color: Tema.superficieAlt
                            border.width: noItem.ponte ? 2 : 1
                            border.color: !noItem.conectado ? Tema.perigo
                                          : (noItem.ponte ? Tema.destaque : Tema.bordaForte)
                            opacity: noItem.conectado ? 1 : 0.4
                            Behavior on opacity { NumberAnimation { duration: 300 } }
                            Behavior on color { ColorAnimation { duration: Tema.duracaoTroca } }

                            Column {
                                anchors.centerIn: parent
                                spacing: pagina.espacoCartao(pagina.tamNo)

                                Image {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    source: noItem.ponte ? "img/ponte.svg" : "img/no_ar.svg"
                                    width: pagina.tamIcone(pagina.tamNo)
                                    height: width
                                    sourceSize.width: 128
                                    sourceSize.height: 128
                                    fillMode: Image.PreserveAspectFit
                                    smooth: true
                                }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    width: noItem.width - 10
                                    text: noItem.nome
                                    color: Tema.texto
                                    font.family: Tema.fonte
                                    font.weight: Font.Bold
                                    font.pixelSize: pagina.fonteNome(pagina.tamNo)
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                }
                                // RSSI do enlace com o pai: bolinha na cor da faixa + "−61 dBm".
                                // Nó conectado ainda sem medida mostra "sem medida";
                                // ponte e desconectado ficam com a linha vazia.
                                Item {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    visible: pagina.temRssiNaMalha
                                    width: noItem.width - 10
                                    height: Math.ceil(pagina.fonteRssi(pagina.tamNo) * 1.4)

                                    Row {
                                        anchors.centerIn: parent
                                        spacing: Math.max(3, Math.round(pagina.tamNo * 0.04))
                                        visible: !noItem.ponte && noItem.conectado

                                        Rectangle {
                                            anchors.verticalCenter: parent.verticalCenter
                                            visible: noItem.faixa !== ""
                                            width: Math.round(pagina.fonteRssi(pagina.tamNo) * 0.7)
                                            height: width
                                            radius: width / 2
                                            color: pagina.corFaixa(noItem.faixa)
                                        }
                                        Text {
                                            anchors.verticalCenter: parent.verticalCenter
                                            text: noItem.faixa !== "" ? Logica.textoRssi(noItem.rssi) : "sem medida"
                                            color: noItem.faixa !== "" ? Tema.texto : Tema.textoSuave
                                            font.family: Tema.fonte
                                            font.weight: noItem.faixa !== "" ? Font.DemiBold : Font.Normal
                                            font.pixelSize: pagina.fonteRssi(pagina.tamNo)
                                        }
                                    }
                                }
                                // SNR do mesmo enlace (só ESP32 manda): pequeno, sem cor.
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    width: noItem.width - 10
                                    visible: pagina.temSnrNaMalha
                                    text: noItem.temSnr ? Logica.textoSnr(noItem.snr) : ""
                                    color: Tema.textoSuave
                                    font.family: Tema.fonte
                                    font.pixelSize: pagina.fonteId(pagina.tamNo)
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                }
                                Text {
                                    anchors.horizontalCenter: parent.horizontalCenter
                                    width: noItem.width - 10
                                    visible: pagina.mostraId(pagina.tamNo)
                                    text: noItem.nodeId
                                    color: Tema.textoSuave
                                    font.family: Tema.fonte
                                    font.pixelSize: pagina.fonteId(pagina.tamNo)
                                    horizontalAlignment: Text.AlignHCenter
                                    elide: Text.ElideRight
                                }
                            }
                        }

                        // Selo "desconectado" (fora do cartão para não ficar apagado junto).
                        Rectangle {
                            anchors.horizontalCenter: parent.horizontalCenter
                            y: -height / 2
                            width: textoSelo.implicitWidth + 16
                            height: textoSelo.implicitHeight + 6
                            radius: height / 2
                            color: Tema.perigo
                            opacity: noItem.conectado ? 0 : 1
                            visible: opacity > 0
                            Behavior on opacity { NumberAnimation { duration: 300 } }

                            Text {
                                id: textoSelo
                                anchors.centerIn: parent
                                text: "desconectado"
                                color: Tema.textoSobreDestaque
                                font.family: Tema.fonte
                                font.pixelSize: Math.max(9, Math.round(pagina.tamNo * 0.08))
                                font.weight: Font.Bold
                            }
                        }
                    }
                }

                // Sem topologia (porta fechada ou nada recebido ainda).
                Column {
                    anchors.centerIn: parent
                    spacing: 12
                    visible: !pagina.temTopologia

                    Image {
                        anchors.horizontalCenter: parent.horizontalCenter
                        source: "img/ponte.svg"
                        width: 96; height: 96
                        sourceSize.width: 192
                        sourceSize.height: 192
                        opacity: Tema.escuro ? 0.55 : 0.35
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: pagina.portaAberta ? "Esperando a ponte responder…"
                                                 : "Conecte a ponte para ver a malha"
                        color: Tema.texto
                        font.family: Tema.fonte
                        font.pixelSize: Tema.fonteBase + 4
                        font.weight: Font.DemiBold
                    }
                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        text: pagina.portaAberta ? "A porta está aberta; a malha aparece assim que a ponte enviar a topologia."
                                                 : "Escolha a porta na barra lateral e clique em Conectar."
                        color: Tema.textoSuave
                        font.family: Tema.fonte
                        font.pixelSize: Tema.fonteBase
                    }
                }
            }
        }

        // ------------------------------------------------------------------
        // Histórico (faixa inferior)
        // ------------------------------------------------------------------
        Cartao {
            id: cartaoHistorico
            Layout.fillWidth: true
            Layout.preferredHeight: Math.max(110, Math.min(190, pagina.height * 0.22))

            Text {
                id: tituloHistorico
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.topMargin: 12
                anchors.leftMargin: Tema.espaco
                text: "Histórico"
                color: Tema.texto
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase + 1
                font.weight: Font.DemiBold
                Accessible.role: Accessible.Heading
            }

            Text {
                anchors.left: parent.left
                anchors.leftMargin: Tema.espaco
                anchors.top: tituloHistorico.bottom
                anchors.topMargin: 10
                visible: modeloHistorico.count === 0
                text: "Nenhum evento ainda."
                color: Tema.textoSuave
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase - 1
            }

            ListView {
                id: listaHistorico
                anchors.top: tituloHistorico.bottom
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                anchors.topMargin: 8
                anchors.leftMargin: Tema.espaco
                anchors.rightMargin: Tema.espaco
                anchors.bottomMargin: 10
                clip: true
                spacing: 4
                model: modeloHistorico
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                add: Transition {
                    NumberAnimation { property: "opacity"; from: 0; to: 1; duration: 300 }
                }
                displaced: Transition {
                    NumberAnimation { property: "y"; duration: 250; easing.type: Easing.OutCubic }
                }

                delegate: Row {
                    id: linhaEvento
                    required property string hora
                    required property string texto
                    required property string tipo
                    spacing: 10
                    height: 22

                    Rectangle {
                        width: 8; height: 8; radius: 4
                        anchors.verticalCenter: parent.verticalCenter
                        color: pagina.corEvento(linhaEvento.tipo)
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: linhaEvento.hora
                        color: Tema.textoSuave
                        font.family: "Consolas"
                        font.pixelSize: Tema.fonteBase - 1
                    }
                    Text {
                        anchors.verticalCenter: parent.verticalCenter
                        text: linhaEvento.texto
                        color: pagina.corTextoEvento(linhaEvento.tipo)
                        font.family: Tema.fonte
                        font.pixelSize: Tema.fonteBase - 1
                        font.weight: linhaEvento.tipo !== "conectou" ? Font.DemiBold : Font.Normal
                    }
                }
            }
        }
    }
}
