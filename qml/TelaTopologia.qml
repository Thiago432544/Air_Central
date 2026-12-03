pragma ComponentBehavior: Bound

import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

// Tela "Topologia": desenha ao vivo a árvore da malha painlessMesh que a ponte
// devolve (estadoMalha.nos), com a ponte no topo, e o histórico embaixo.
//
// Para não piscar a cada topologia (chega a cada ~3 s mesmo sem mudança), os
// nós ficam num ListModel sincronizado por nodeId: linhas existentes só têm os
// campos que mudaram atualizados, nós novos são acrescentados (e só eles fazem
// a animação de entrada) e nós que sumiram saem com um fade curto.
Item {
    id: root

    // Fonte dos dados: o objeto C++ exposto como "estadoMalha". Fica numa
    // propriedade para a tela poder ser carregada com dados de teste.
    property var estado: (typeof estadoMalha !== "undefined") ? estadoMalha : null

    readonly property bool temTopologia: estado ? estado.temTopologia : false
    readonly property int totalConectados: estado ? estado.totalConectados : 0
    readonly property double ultimaAtualizacaoMs: estado ? estado.ultimaAtualizacaoMs : 0

    // Relógio da tela, para o "atualizado há N s".
    property double agoraMs: Date.now()
    readonly property int segundosDesdeAtualizacao:
        Math.max(0, Math.floor((agoraMs - ultimaAtualizacaoMs) / 1000))

    // A ponte para de responder: mais de 6 s sem topologia (2 consultas perdidas).
    readonly property bool semResposta: segundosDesdeAtualizacao > 6

    // Tamanho (largura) do cartão de cada nó; o layout reduz quando há muitos.
    property real tamNo: 130

    // Margem acima da primeira linha, para o selo "desconectado" caber.
    readonly property real topoArvore: 16

    Timer {
        interval: 1000
        repeat: true
        running: root.visible && root.temTopologia
        triggeredOnStart: true
        onTriggered: root.agoraMs = Date.now()
    }

    Connections {
        target: root.estado
        ignoreUnknownSignals: true
        function onMudou() { root.sincronizar() }
    }

    onEstadoChanged: sincronizar()
    Component.onCompleted: sincronizar()

    // ------------------------------------------------------------------
    // Layout da árvore (JS puro)
    // ------------------------------------------------------------------

    // Medidas do cartão em função da largura "tam" (usadas pelo layout e pelo
    // delegate, para o conteúdo sempre caber no cartão). Cartão estreito
    // (árvore muito larga/funda ou janela pequena) esconde o nodeId.
    function tamIcone(tam) { return Math.round(tam * 0.48) }
    function fonteNome(tam) { return Math.max(10, Math.round(tam * 0.12)) }
    function fonteId(tam) { return Math.max(9, Math.round(tam * 0.085)) }
    function mostraId(tam) { return tam >= 80 }
    function espacoCartao(tam) { return Math.round(tam * 0.02) }
    function alturaCartao(tam) {
        var h = tamIcone(tam) + Math.ceil(fonteNome(tam) * 1.4)
                + 2 * Math.max(6, Math.round(tam * 0.07))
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
        var passoY = Math.min(175, (altura - root.topoArvore) / niveis)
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
                cy: Math.round(root.topoArvore + prof[id] * passoY + hCartao / 2)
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

        // Sem tamanho ainda (tela sendo criada): espera o onWidthChanged, para
        // os nós não nascerem no canto e voarem para o lugar.
        if (areaArvore.width <= 0 || areaArvore.height <= 0)
            return

        var lista = listaAtual()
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

    function corEvento(tipo) {
        if (tipo === "caiu") return "#dc2626"
        if (tipo === "voltou") return "#16a34a"
        return "#64748b"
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

    // ------------------------------------------------------------------
    // Cabeçalho
    // ------------------------------------------------------------------
    RowLayout {
        id: cabecalho
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.margins: 20
        height: 50
        spacing: 16

        Button {
            id: botaoVoltar
            text: "← Voltar"
            Layout.preferredWidth: 110; Layout.preferredHeight: 42
            font.pixelSize: 13; font.bold: true
            contentItem: Text { text: botaoVoltar.text; font: botaoVoltar.font; color: "#334155"; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter }
            background: Rectangle { color: botaoVoltar.pressed ? "#e2e8f0" : "#ffffff"; border.color: "#cbd5e1"; radius: 10 }
            onClicked: { if (typeof stackView !== "undefined") stackView.pop() }
        }

        ColumnLayout {
            spacing: 2
            Layout.fillWidth: true

            Text {
                Layout.fillWidth: true
                text: "Topologia da malha"
                font.pixelSize: 20
                font.bold: true
                color: "#333333"
                elide: Text.ElideRight
            }
            Text {
                Layout.fillWidth: true
                text: root.temTopologia
                      ? root.totalConectados + (root.totalConectados === 1 ? " nó conectado" : " nós conectados")
                        + " · atualizado há " + root.segundosDesdeAtualizacao + " s"
                      : "Conecte a ponte para ver a malha"
                font.pixelSize: 13
                color: "#64748b"
                elide: Text.ElideRight
            }
        }

        // Selo "ao vivo"
        Rectangle {
            visible: root.temTopologia
            Layout.preferredHeight: 30
            Layout.preferredWidth: textoAoVivo.implicitWidth + 34
            radius: 15
            color: root.semResposta ? "#f1f5f9" : "#dcfce7"
            border.color: root.semResposta ? "#cbd5e1" : "#86efac"

            Rectangle {
                width: 9; height: 9; radius: 4.5
                color: root.semResposta ? "#94a3b8" : "#22c55e"
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 11
            }
            Text {
                id: textoAoVivo
                text: root.semResposta ? "sem resposta" : "ao vivo"
                font.pixelSize: 12
                font.bold: true
                color: root.semResposta ? "#64748b" : "#15803d"
                anchors.verticalCenter: parent.verticalCenter
                anchors.left: parent.left
                anchors.leftMargin: 25
            }
        }
    }

    // ------------------------------------------------------------------
    // Árvore
    // ------------------------------------------------------------------
    Rectangle {
        id: cartaoArvore
        anchors.top: cabecalho.bottom
        anchors.topMargin: 12
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: cartaoHistorico.top
        anchors.leftMargin: 20
        anchors.rightMargin: 20
        anchors.bottomMargin: 14
        color: "#ffffff"
        radius: 12
        border.color: "#e2e8f0"

        Item {
            id: areaArvore
            anchors.fill: parent
            anchors.margins: 16

            // Tamanho mudou: recalcula (sincronizar só mexe no que mudou).
            onWidthChanged: root.sincronizar()
            onHeightChanged: root.sincronizar()

            // Linhas pai → filho. Lê a posição atual de cada cartão, então
            // acompanha as animações de posição, entrada e saída.
            Canvas {
                id: linhas
                anchors.fill: parent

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

                        ctx.save()
                        ctx.globalAlpha = filho.conectado ? alfa : alfa * 0.55
                        ctx.strokeStyle = filho.conectado ? "#22c55e" : "#ef4444"
                        ctx.lineWidth = filho.conectado ? 3 : 2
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
                    required property real cx
                    required property real cy
                    required property bool saindo

                    width: root.tamNo
                    height: root.alturaCartao(root.tamNo)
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

                    Rectangle {
                        id: cartao
                        anchors.fill: parent
                        radius: 12
                        color: "#ffffff"
                        border.width: noItem.ponte ? 2 : 1
                        border.color: !noItem.conectado ? "#fca5a5"
                                      : (noItem.ponte ? "#22c55e" : "#cbd5e1")
                        opacity: noItem.conectado ? 1 : 0.4
                        Behavior on opacity { NumberAnimation { duration: 300 } }

                        Column {
                            anchors.centerIn: parent
                            spacing: root.espacoCartao(root.tamNo)

                            Image {
                                anchors.horizontalCenter: parent.horizontalCenter
                                source: noItem.ponte ? "img/ponte.svg" : "img/no_ar.svg"
                                width: root.tamIcone(root.tamNo)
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
                                font.bold: true
                                font.pixelSize: root.fonteNome(root.tamNo)
                                color: "#1e293b"
                                horizontalAlignment: Text.AlignHCenter
                                elide: Text.ElideRight
                            }
                            Text {
                                anchors.horizontalCenter: parent.horizontalCenter
                                width: noItem.width - 10
                                visible: root.mostraId(root.tamNo)
                                text: noItem.nodeId
                                font.pixelSize: root.fonteId(root.tamNo)
                                color: "#94a3b8"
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
                        color: "#ef4444"
                        opacity: noItem.conectado ? 0 : 1
                        visible: opacity > 0
                        Behavior on opacity { NumberAnimation { duration: 300 } }

                        Text {
                            id: textoSelo
                            anchors.centerIn: parent
                            text: "desconectado"
                            color: "#ffffff"
                            font.pixelSize: Math.max(9, Math.round(root.tamNo * 0.08))
                            font.bold: true
                        }
                    }
                }
            }

            // Sem topologia (porta fechada ou nada recebido ainda).
            Column {
                anchors.centerIn: parent
                spacing: 12
                visible: !root.temTopologia

                Image {
                    anchors.horizontalCenter: parent.horizontalCenter
                    source: "img/ponte.svg"
                    width: 96; height: 96
                    sourceSize.width: 192
                    sourceSize.height: 192
                    opacity: 0.35
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Conecte a ponte para ver a malha"
                    font.pixelSize: 18
                    font.bold: true
                    color: "#64748b"
                }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    text: "Escolha a porta na lista e clique em \"🛜 Conectar\"."
                    font.pixelSize: 13
                    color: "#94a3b8"
                }
            }
        }
    }

    // ------------------------------------------------------------------
    // Histórico (faixa inferior)
    // ------------------------------------------------------------------
    Rectangle {
        id: cartaoHistorico
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 20
        height: Math.max(110, Math.min(190, root.height * 0.22))
        color: "#ffffff"
        radius: 12
        border.color: "#e2e8f0"

        Text {
            id: tituloHistorico
            anchors.top: parent.top
            anchors.left: parent.left
            anchors.topMargin: 12
            anchors.leftMargin: 16
            text: "Histórico"
            font.pixelSize: 14
            font.bold: true
            color: "#333333"
        }

        Text {
            anchors.left: parent.left
            anchors.leftMargin: 16
            anchors.top: tituloHistorico.bottom
            anchors.topMargin: 10
            visible: modeloHistorico.count === 0
            text: "Nenhum evento ainda."
            font.pixelSize: 13
            color: "#94a3b8"
        }

        ListView {
            id: listaHistorico
            anchors.top: tituloHistorico.bottom
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.topMargin: 8
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            anchors.bottomMargin: 10
            clip: true
            spacing: 4
            model: modeloHistorico
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }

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
                    color: root.corEvento(linhaEvento.tipo)
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: linhaEvento.hora
                    font.pixelSize: 13
                    font.family: "Consolas"
                    color: "#64748b"
                }
                Text {
                    anchors.verticalCenter: parent.verticalCenter
                    text: linhaEvento.texto
                    font.pixelSize: 13
                    font.bold: linhaEvento.tipo !== "conectou"
                    color: root.corEvento(linhaEvento.tipo)
                }
            }
        }
    }
}
