pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Barra lateral fixa: marca, menu das páginas e, embaixo, a porta da ponte
// (seletor + Conectar/Desconectar guiado por receiveData.conexaoMudou) e o
// seletor de tema ☀/☾.
Rectangle {
    id: barra

    // Página aberta (índice no menu) e pedido de troca.
    property int pagina: 0
    signal paginaEscolhida(int indice)

    // Estado real da porta, vindo de conexaoMudou.
    property bool conectada: false
    property string portaConectada: ""

    // A ponte não conseguiu abrir a porta (ocupada, inexistente...). O Main mostra o aviso.
    signal falhaAoConectar(string porta)

    // Relê as portas do sistema e mantém a escolhida (pelo nome) se ela ainda existe.
    function atualizarPortas() {
        if (typeof receiveData === "undefined") return
        let escolhida = comboPorta.currentText
        comboPorta.model = receiveData.list_ports()
        let i = comboPorta.model.indexOf(escolhida)
        if (i >= 0) comboPorta.currentIndex = i
    }

    implicitWidth: 220
    color: Tema.barraLateral
    Behavior on color { ColorAnimation { duration: Tema.duracaoTroca } }

    // No escuro a barra é quase da cor da página: um filete marca a borda.
    Rectangle {
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        width: 1
        color: Tema.borda
        visible: Tema.escuro
    }

    // O rótulo segue o estado real da porta (botão, cabo solto ou falha ao abrir).
    Connections {
        target: (typeof receiveData !== "undefined") ? receiveData : null
        function onConexaoMudou(aberta) {
            barra.conectada = aberta
            if (!aberta)
                barra.atualizarPortas()
        }
    }

    // A lista é refeita toda vez que o seletor abre (cabo religado, placa ligada depois).
    Connections {
        target: comboPorta.popup
        function onAboutToShow() { barra.atualizarPortas() }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 12
        spacing: 4

        // ---- Marca ----
        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 56
            Layout.leftMargin: 8
            spacing: 10

            Image {
                source: "icon.svg"
                sourceSize.width: 28
                sourceSize.height: 28
                Layout.preferredWidth: 28
                Layout.preferredHeight: 28
                fillMode: Image.PreserveAspectFit
            }

            Text {
                Layout.fillWidth: true
                text: "Central"
                color: Tema.barraLateralTextoAtivo
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase + 4
                font.weight: Font.Bold
            }
        }

        // ---- Menu (mesma ordem das páginas no Main) ----
        Repeater {
            model: [
                { icone: "▦", texto: "Salas" },
                { icone: "◈", texto: "Topologia" },
                { icone: "⏱", texto: "Automações" },
                { icone: "⌁", texto: "Códigos IR" }
            ]

            ItemMenu {
                required property var modelData
                required property int index
                Layout.fillWidth: true
                icone: modelData.icone
                texto: modelData.texto
                ativo: barra.pagina === index
                onClicado: barra.paginaEscolhida(index)
            }
        }

        Item { Layout.fillHeight: true }

        // ---- Porta da ponte ----
        Text {
            text: "PORTA DA PONTE"
            color: Tema.barraLateralTexto
            font.family: Tema.fonte
            font.pixelSize: Tema.fontePequena - 1
            font.weight: Font.DemiBold
            font.letterSpacing: 0.6
            Layout.leftMargin: 4
        }

        Seletor {
            id: comboPorta
            Layout.fillWidth: true
            model: (typeof receiveData !== "undefined") ? receiveData.list_ports() : ["COM1", "COM2"]
            Accessible.name: "Porta serial da ponte"
        }

        Botao {
            Layout.fillWidth: true
            Layout.topMargin: 4
            tipo: barra.conectada ? "perigo" : "primario"
            text: barra.conectada ? "Desconectar" : "Conectar"
            onClicked: {
                var porta = comboPorta.currentText.trim()
                if (porta === "" || typeof receiveData === "undefined") return
                barra.portaConectada = porta
                let eraConectada = barra.conectada
                let abriu = receiveData.conectar(porta)   // o rótulo é atualizado por conexaoMudou
                if (!abriu && !eraConectada)
                    barra.falhaAoConectar(porta)
            }
        }

        Selo {
            Layout.topMargin: 6
            Layout.leftMargin: 2
            tipo: barra.conectada ? "sucesso" : "neutro"
            texto: barra.conectada ? barra.portaConectada + " conectada" : "Ponte desconectada"
        }

        // ---- Tema claro / escuro ----
        Rectangle {
            id: seletorTema
            Layout.fillWidth: true
            Layout.topMargin: 14
            implicitHeight: 34
            radius: Tema.raioPequeno
            color: Tema.barraLateralAtiva

            Accessible.role: Accessible.Button
            Accessible.name: Tema.escuro ? "Mudar para o tema claro" : "Mudar para o tema escuro"
            Accessible.onPressAction: Tema.escuro = !Tema.escuro

            // Metade marcada = tema atual.
            Rectangle {
                width: parent.width / 2 - 4
                height: parent.height - 6
                y: 3
                x: Tema.escuro ? parent.width / 2 + 1 : 3
                radius: Tema.raioPequeno - 2
                color: Tema.barraLateral
                Behavior on x { NumberAnimation { duration: Tema.duracaoTroca } }
            }

            Row {
                anchors.fill: parent

                Text {
                    width: parent.width / 2
                    height: parent.height
                    text: "☀  Claro"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: Tema.escuro ? Tema.barraLateralTexto : Tema.barraLateralTextoAtivo
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fontePequena
                    font.weight: Tema.escuro ? Font.Normal : Font.DemiBold
                }

                Text {
                    width: parent.width / 2
                    height: parent.height
                    text: "☾  Escuro"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                    color: Tema.escuro ? Tema.barraLateralTextoAtivo : Tema.barraLateralTexto
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fontePequena
                    font.weight: Tema.escuro ? Font.DemiBold : Font.Normal
                }
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: Tema.escuro = !Tema.escuro
            }
        }
    }
}
