import QtQuick
import QtQuick.Layouts
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)
import "logica.js" as Logica

// Cartão de uma sala na página Salas: ponto de estado na malha, nome editável
// (✔ manda o Change_ID, ✖ desfaz), selos Ligado/Desligado e "desconectado",
// próxima automação, temperatura grande com −/+, liga/desliga e ⏱.
// Os comandos passam pelo EstadoSalas (`estado`).
Cartao {
    id: cartao

    required property var estado
    required property string nome
    required property string status
    required property string temperatura
    // Relógio da página (atualizado a cada minuto) para a "próxima automação".
    property date agora: new Date()

    signal abrirAutomacoes(string sala)

    readonly property bool ligado: status === "Ligado"
    // "sem_info" | "conectada" | "desconectada" (mesma regra da tela antiga).
    readonly property string estadoMalhaSala: estado ? estado.estadoMalhaDaSala(nome) : "sem_info"
    readonly property bool desconectada: estadoMalhaSala === "desconectada"

    opacity: desconectada ? 0.5 : 1.0
    implicitHeight: conteudo.implicitHeight + 2 * Tema.espaco

    // Cada clique em +/− só atualiza a tela; o IR é disparado uma vez,
    // com o valor final, 600 ms depois do último clique.
    Timer {
        id: debounceTemp
        interval: 600
        repeat: false
        onTriggered: { if (!cartao.desconectada) cartao.estado.enviarTemperatura(cartao.nome) }
    }

    // Limites de antes: desce até 16, sobe até 30.
    function diminuirTemperatura() {
        let tempAtual = parseInt(temperatura)
        if (tempAtual > 16) {
            estado.definirTemperatura(nome, tempAtual - 1)
            debounceTemp.restart()
        }
    }

    function aumentarTemperatura() {
        let tempAtual = parseInt(temperatura)
        if (tempAtual < 30) {
            estado.definirTemperatura(nome, tempAtual + 1)
            debounceTemp.restart()
        }
    }

    ColumnLayout {
        id: conteudo
        anchors.fill: parent
        anchors.margins: Tema.espaco
        spacing: 10

        // ---- Nome e selos ----
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Rectangle {
                id: pontoMalha
                Layout.preferredWidth: 10
                Layout.preferredHeight: 10
                radius: 5
                color: cartao.estadoMalhaSala === "conectada" ? Tema.destaque
                     : cartao.desconectada ? Tema.perigo : Tema.textoSuave
                Accessible.role: Accessible.Indicator
                Accessible.name: cartao.estadoMalhaSala === "conectada" ? "na malha"
                               : cartao.desconectada ? "fora da malha" : "sem informação da malha"
            }

            TextInput {
                id: campoNome
                Layout.fillWidth: true
                Layout.minimumWidth: 60
                text: cartao.nome
                color: Tema.texto
                selectionColor: Tema.destaque
                selectedTextColor: Tema.textoSobreDestaque
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase + 4
                font.weight: Font.Bold
                selectByMouse: true
                clip: true
                Accessible.name: "Nome da sala"

                Rectangle {
                    anchors.bottom: parent.bottom
                    width: parent.width
                    height: 2
                    color: parent.activeFocus ? Tema.destaque : Tema.transparente
                }
            }

            Botao {
                tipo: "primario"
                text: "✔"
                implicitWidth: 28
                implicitHeight: 28
                leftPadding: 0
                rightPadding: 0
                font.pixelSize: Tema.fontePequena
                visible: campoNome.text !== cartao.nome && campoNome.text.trim() !== ""
                Accessible.name: "Salvar o novo nome"
                onClicked: cartao.estado.renomearSala(cartao.nome, campoNome.text.trim())
            }

            Botao {
                tipo: "perigo"
                text: "✖"
                implicitWidth: 28
                implicitHeight: 28
                leftPadding: 0
                rightPadding: 0
                font.pixelSize: Tema.fontePequena
                visible: campoNome.text !== cartao.nome
                Accessible.name: "Desfazer o novo nome"
                onClicked: campoNome.text = cartao.nome
            }

            Selo {
                texto: cartao.ligado ? "Ligado" : "Desligado"
                tipo: cartao.ligado ? "sucesso" : "neutro"
            }

            Selo {
                visible: cartao.desconectada
                texto: "desconectado"
                tipo: "perigo"
            }
        }

        // ---- Próxima automação + atalho para as regras da sala ----
        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                Layout.fillWidth: true
                text: {
                    const regras = cartao.estado && cartao.estado.regras ? cartao.estado.regras[cartao.nome] : null
                    return Logica.textoProxima(regras || [], cartao.agora)
                }
                color: Tema.textoSuave
                font.family: Tema.fonte
                font.pixelSize: Tema.fontePequena + 1
                elide: Text.ElideRight
            }

            Botao {
                tipo: "icone"
                text: "⏱"
                implicitWidth: 30
                implicitHeight: 30
                font.pixelSize: Tema.fonteBase
                Accessible.name: "Automações de " + cartao.nome
                onClicked: cartao.abrirAutomacoes(cartao.nome)
            }
        }

        // ---- Temperatura e controles ----
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: 4
            spacing: 8

            Text {
                text: cartao.temperatura + "°C"
                color: cartao.ligado ? Tema.texto : Tema.textoSuave
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteGrande
                font.weight: Font.Light
                Accessible.name: "Temperatura " + cartao.temperatura + " graus"
            }

            Item { Layout.fillWidth: true }

            Botao {
                tipo: "icone"
                text: "−"
                enabled: !cartao.desconectada
                Accessible.name: "Diminuir temperatura"
                onClicked: cartao.diminuirTemperatura()
            }

            Botao {
                tipo: "icone"
                text: "+"
                enabled: !cartao.desconectada
                Accessible.name: "Aumentar temperatura"
                onClicked: cartao.aumentarTemperatura()
            }

            Botao {
                tipo: cartao.ligado ? "primario" : "icone"
                text: "⏻"
                implicitWidth: Tema.alturaControle
                leftPadding: 0
                rightPadding: 0
                font.pixelSize: Tema.fonteBase + 4
                enabled: !cartao.desconectada
                Accessible.name: cartao.ligado ? "Desligar" : "Ligar"
                onClicked: cartao.estado.ligarDesligar(cartao.nome)
            }
        }
    }
}
