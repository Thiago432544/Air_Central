pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Janela principal: barra lateral à esquerda e as páginas à direita (todas
// criadas uma vez e mantidas vivas; a barra só troca qual aparece). O estado
// das salas vive aqui desde o início, e os avisos globais (toast de
// confirmação, erro, progresso da sincronização) ficam por cima de tudo.
ApplicationWindow {
    id: janela
    visible: true
    width: 1280
    height: 800
    minimumWidth: 1000
    minimumHeight: 650
    title: "Central"
    color: Tema.fundo

    // Índice da página aberta, na ordem da barra lateral:
    // 0 Salas, 1 Topologia, 2 Automações, 3 Códigos IR.
    property int pagina: 0

    // Atalho ⏱ de uma sala. (O filtro pela sala chega com a página Automações.)
    function abrirAutomacoes(sala) {
        pagina = 2
    }

    EstadoSalas {
        id: estadoSalas
    }

    RowLayout {
        anchors.fill: parent
        spacing: 0

        BarraLateral {
            id: barraLateral
            Layout.preferredWidth: 220
            Layout.fillHeight: true
            pagina: janela.pagina
            onPaginaEscolhida: (indice) => janela.pagina = indice
        }

        StackLayout {
            id: paginas
            Layout.fillWidth: true
            Layout.fillHeight: true
            currentIndex: janela.pagina

            PaginaSalas {
                estado: estadoSalas
                onAbrirAutomacoes: (sala) => janela.abrirAutomacoes(sala)
                onAtualizarPedido: {
                    estadoSalas.atualizarAgora()
                    barraLateral.atualizarPortas()
                }
            }

            TelaTopologia {}

            // Página Automações: chega no próximo passo.
            Item {
                Text {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 24
                    text: "Automações"
                    color: Tema.texto
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fonteTitulo
                    font.weight: Font.Bold
                }
            }

            // Os códigos IR são por sala: a tela recebe as salas da lista.
            TelaCadastro {
                salas: estadoSalas.nomesDaLista
            }
        }
    }

    // ------------------------------------------------------------------
    // Avisos globais
    // ------------------------------------------------------------------

    Connections {
        target: (typeof sendData !== "undefined") ? sendData : null
        ignoreUnknownSignals: true

        function onErrorOccurred(errorMessage) {
            textoErro.text = errorMessage
            popupErro.open()
        }

        // Tarefa 2: o nó não confirmou o comando depois de todas as tentativas.
        // (A volta do botão ao estado confirmado é feita pelo EstadoSalas.)
        function onDeliveryFailed(idEsp, command) {
            textoErro.text = "Sem confirmação de \"" + idEsp + "\" para \"" + command
                           + "\" depois de 3 tentativas. O comando pode não ter sido executado."
            popupErro.open()
        }

        // Tarefa 2: o nó confirmou (Ack) que executou o comando.
        function onDeliveryConfirmed(idEsp, command, rttMs) {
            textoConfirmacao.text = "✓  " + idEsp + ": \"" + command + "\" confirmado (" + rttMs + " ms)"
            avisoConfirmacao.opacity = 1
            timerConfirmacao.restart()
        }

        function onSyncStarted(totalPacotes) {
            barraProgresso.to = totalPacotes
            barraProgresso.value = 0
            telaCarregamento.open()
        }

        function onSyncProgress(pacotesRestantes) {
            barraProgresso.value = barraProgresso.to - pacotesRestantes
        }

        function onSyncFinished() {
            telaCarregamento.close()
        }
    }

    // Aviso rápido de entrega confirmada: embaixo, no centro da área das
    // páginas, e some sozinho.
    Rectangle {
        id: avisoConfirmacao
        x: paginas.x + (paginas.width - width) / 2
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 24
        width: textoConfirmacao.implicitWidth + 40
        height: 42
        radius: height / 2
        color: Tema.destaque
        opacity: 0
        visible: opacity > 0
        z: 100

        Behavior on opacity { NumberAnimation { duration: 250 } }

        Accessible.role: Accessible.AlertMessage
        Accessible.name: textoConfirmacao.text

        Text {
            id: textoConfirmacao
            anchors.centerIn: parent
            color: Tema.textoSobreDestaque
            font.family: Tema.fonte
            font.pixelSize: Tema.fonteBase
            font.weight: Font.DemiBold
        }

        Timer {
            id: timerConfirmacao
            interval: 2500
            onTriggered: avisoConfirmacao.opacity = 0
        }
    }

    // Erro de conexão / comando sem confirmação.
    Popup {
        id: popupErro
        anchors.centerIn: Overlay.overlay
        width: 380
        padding: 24
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            color: Tema.superficie
            radius: Tema.raio
            border.color: Tema.perigo
            border.width: 2
        }

        contentItem: ColumnLayout {
            spacing: 14

            Text {
                text: "⚠️ Erro de Conexão"
                color: Tema.perigo
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase + 3
                font.weight: Font.Bold
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                id: textoErro
                text: "Mensagem de erro aqui"
                color: Tema.texto
                wrapMode: Text.WordWrap
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase
                Layout.fillWidth: true
                horizontalAlignment: Text.AlignHCenter
            }

            Botao {
                tipo: "secundario"
                text: "Ok, entendi"
                Layout.alignment: Qt.AlignHCenter
                onClicked: popupErro.close()
            }
        }
    }

    // Progresso da sincronização (⏱ Sincronizar).
    Popup {
        id: telaCarregamento
        anchors.centerIn: Overlay.overlay
        width: 340
        padding: 24
        modal: true
        closePolicy: Popup.NoAutoClose

        background: Rectangle {
            color: Tema.superficie
            radius: Tema.raio
            border.color: Tema.borda
            border.width: 1
        }

        contentItem: ColumnLayout {
            spacing: 18

            Text {
                text: "Sincronizando a Malha Mesh..."
                color: Tema.texto
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase + 2
                font.weight: Font.DemiBold
                Layout.alignment: Qt.AlignHCenter
            }

            ProgressBar {
                id: barraProgresso
                Layout.fillWidth: true
                from: 0
                to: 100
                value: 0

                background: Rectangle {
                    implicitWidth: 250
                    implicitHeight: 8
                    radius: 4
                    color: Tema.superficieAlt
                }

                contentItem: Item {
                    implicitHeight: 8
                    Rectangle {
                        width: barraProgresso.visualPosition * parent.width
                        height: parent.height
                        radius: 4
                        color: Tema.destaque
                    }
                }
            }
        }
    }
}
