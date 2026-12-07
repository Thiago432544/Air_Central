import QtQuick
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Item da barra lateral: símbolo + texto. `ativo` marca a página aberta
// (fundo mais claro e um filete verde à esquerda). Clique → sinal clicado().
Rectangle {
    id: item

    property string icone: ""
    property string texto: ""
    property bool ativo: false

    signal clicado()

    implicitWidth: 196
    implicitHeight: 40
    radius: Tema.raioPequeno
    color: ativo || area.pressed ? Tema.barraLateralAtiva : Tema.transparente
    opacity: enabled ? 1 : 0.45

    Behavior on color { ColorAnimation { duration: Tema.duracaoTroca } }

    Accessible.role: Accessible.Button
    Accessible.name: texto
    Accessible.onPressAction: item.clicado()

    // Hover: o mesmo fundo do ativo, mais leve.
    Rectangle {
        anchors.fill: parent
        radius: parent.radius
        color: Tema.barraLateralAtiva
        opacity: area.containsMouse && !item.ativo && !area.pressed ? 0.6 : 0
        Behavior on opacity { NumberAnimation { duration: Tema.duracaoTroca } }
    }

    Rectangle {
        visible: item.ativo
        width: 3
        height: parent.height - 16
        radius: 1.5
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        color: Tema.destaque
    }

    Row {
        anchors.left: parent.left
        anchors.leftMargin: 14
        anchors.verticalCenter: parent.verticalCenter
        spacing: 12

        Text {
            width: 20
            text: item.icone
            horizontalAlignment: Text.AlignHCenter
            color: item.ativo ? Tema.destaque : Tema.barraLateralTexto
            font.family: Tema.fonte
            font.pixelSize: Tema.fonteBase + 2
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            text: item.texto
            color: item.ativo ? Tema.barraLateralTextoAtivo : Tema.barraLateralTexto
            font.family: Tema.fonte
            font.pixelSize: Tema.fonteBase
            font.weight: item.ativo ? Font.DemiBold : Font.Normal
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    MouseArea {
        id: area
        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        onClicked: item.clicado()
    }
}
