pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)
import "logica.js" as Logica

// Página "Salas": botões do topo (Importar SACI, Sincronizar, 🔄), faixa de
// indicadores e um cartão por sala. Só lê o EstadoSalas e chama as funções dele.
Item {
    id: pagina

    required property var estado

    // ⏱ de um cartão: o Main troca para a página Automações.
    signal abrirAutomacoes(string sala)
    // 🔄: o Main refaz a lista de salas e a lista de portas da barra lateral.
    signal atualizarPedido()

    // Relógio para a "próxima automação" dos cartões (a cada minuto).
    property date agora: new Date()
    // O primeiro tick cai na virada do minuto; cada tick realinha o seguinte.
    Timer {
        interval: Logica.msAteProximoMinuto(Date.now())
        repeat: true
        running: true
        onTriggered: {
            pagina.agora = new Date()
            interval = Logica.msAteProximoMinuto(Date.now())
        }
    }

    readonly property int totalSalas: estado.nomesDaLista.length
    readonly property int naMalha: Logica.contarNaMalha(estado.nomesDaLista,
        (typeof estadoMalha !== "undefined") ? estadoMalha.salasConectadas : [])
    readonly property int ligadas: {
        estado.revisao   // recalcula quando o status de alguma sala muda
        return Logica.contarLigadas(estado.statuses())
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: Tema.espaco

        // ---- Título e ações ----
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Text {
                text: "Salas"
                color: Tema.texto
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteTitulo
                font.weight: Font.Bold
                Accessible.role: Accessible.Heading
            }

            Item { Layout.fillWidth: true }

            Botao {
                tipo: "secundario"
                text: "Importar SACI"
                onClicked: pagina.estado.importarSaci()
            }

            Botao {
                tipo: "primario"
                text: "⏱  Sincronizar"
                Accessible.name: "Sincronizar horários e códigos com as salas"
                onClicked: pagina.estado.sincronizar()
            }

            Botao {
                tipo: "icone"
                text: "🔄"
                Accessible.name: "Atualizar a lista de salas"
                onClicked: pagina.atualizarPedido()
            }
        }

        // ---- Indicadores ----
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Indicador {
                Layout.fillWidth: true
                rotulo: "Na malha"
                valor: String(pagina.naMalha)
                detalhe: "/ " + pagina.totalSalas
            }

            Indicador {
                Layout.fillWidth: true
                rotulo: "Ligados"
                valor: String(pagina.ligadas)
                corValor: pagina.ligadas > 0 ? Tema.destaque : Tema.texto
            }

            Indicador {
                Layout.fillWidth: true
                rotulo: "Último comando"
                valor: pagina.estado.ultimoRttMs >= 0 ? String(pagina.estado.ultimoRttMs) : "—"
                detalhe: pagina.estado.ultimoRttMs >= 0 ? "ms" : ""
            }
        }

        // ---- Cartões das salas ----
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            GridView {
                id: grade
                anchors.fill: parent
                anchors.leftMargin: -6
                anchors.rightMargin: -6
                visible: count > 0
                clip: true
                model: pagina.estado.modelo
                boundsBehavior: Flickable.StopAtBounds

                // Colunas de pelo menos ~320 px; 6 px de folga de cada lado do cartão.
                readonly property int colunas: Math.max(1, Math.floor(width / 330))
                cellWidth: Math.floor(width / colunas)
                cellHeight: 188

                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: Item {
                    id: celula
                    required property string name
                    required property string status
                    required property string targetTemp

                    width: grade.cellWidth
                    height: grade.cellHeight

                    CartaoSala {
                        anchors.fill: parent
                        anchors.margins: 6
                        estado: pagina.estado
                        nome: celula.name
                        status: celula.status
                        temperatura: celula.targetTemp
                        agora: pagina.agora
                        onAbrirAutomacoes: (sala) => pagina.abrirAutomacoes(sala)
                    }
                }
            }

            // Estado vazio
            Cartao {
                visible: grade.count === 0
                anchors.top: parent.top
                anchors.left: parent.left
                anchors.right: parent.right
                implicitHeight: textoVazio.implicitHeight + 4 * Tema.espaco

                Text {
                    id: textoVazio
                    anchors.centerIn: parent
                    width: parent.width - 4 * Tema.espaco
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WordWrap
                    text: "Nenhuma sala ainda — conecte a ponte"
                    color: Tema.textoSuave
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fonteBase + 1
                }
            }
        }
    }
}
