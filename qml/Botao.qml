import QtQuick
import QtQuick.Controls
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Botão no estilo do tema. É um Button comum (text, enabled, onClicked...),
// com quatro aparências escolhidas por `tipo`:
//   "primario"   verde cheio (ação principal da tela)
//   "secundario" superfície com borda (ações comuns)
//   "perigo"     vermelho cheio (apagar, desconectar)
//   "icone"      quadrado com um símbolo (−, +, ⏻, 🔄...)
Button {
    id: botao

    property string tipo: "primario"

    readonly property bool _cheio: tipo === "primario" || tipo === "perigo"
    readonly property bool _icone: tipo === "icone"
    readonly property int _nivel: !enabled ? 0 : (down ? 2 : (hovered ? 1 : 0))

    implicitHeight: Tema.alturaControle
    implicitWidth: _icone ? Tema.alturaControle
                          : Math.max(Tema.alturaControle * 2,
                                     implicitContentWidth + leftPadding + rightPadding)
    padding: _icone ? 0 : 8
    leftPadding: _icone ? 0 : Tema.espaco
    rightPadding: _icone ? 0 : Tema.espaco

    font.family: Tema.fonte
    font.pixelSize: _icone ? Tema.fonteBase + 4 : Tema.fonteBase
    font.weight: _cheio ? Font.DemiBold : Font.Medium

    hoverEnabled: true
    opacity: enabled ? 1 : 0.45

    HoverHandler { cursorShape: botao.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

    contentItem: Text {
        text: botao.text
        font: botao.font
        color: botao._cheio ? Tema.textoSobreDestaque : Tema.texto
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: Tema.raioPequeno
        border.width: botao.tipo === "secundario" ? 1 : 0
        border.color: botao.visualFocus ? Tema.destaque : Tema.borda
        color: {
            switch (botao.tipo) {
            case "perigo":
                return botao._nivel ? Tema.realce(Tema.perigo, botao._nivel) : Tema.perigo
            case "secundario":
                return botao._nivel === 2 ? Tema.borda
                     : botao._nivel === 1 ? Tema.superficieAlt : Tema.superficie
            case "icone":
                return botao._nivel ? Tema.realce(Tema.superficieAlt, botao._nivel) : Tema.superficieAlt
            default:
                return botao._nivel ? Tema.realce(Tema.destaque, botao._nivel) : Tema.destaque
            }
        }

        Behavior on color { ColorAnimation { duration: Tema.duracaoTroca } }
    }
}
