pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Effects
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Caixa de seleção no estilo do tema. É um ComboBox comum: model, textRole,
// valueRole, currentIndex, currentValue, onActivated... funcionam como sempre.
// A lista que abre também segue o tema (claro ou escuro).
ComboBox {
    id: seletor

    implicitHeight: Tema.alturaControle
    leftPadding: 12
    rightPadding: 12 + indicador.width + 8

    font.family: Tema.fonte
    font.pixelSize: Tema.fonteBase
    hoverEnabled: true
    opacity: enabled ? 1 : 0.45

    HoverHandler { cursorShape: seletor.enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }

    contentItem: Text {
        text: seletor.displayText
        font: seletor.font
        color: Tema.texto
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        id: indicador
        x: seletor.width - width - 12
        y: (seletor.height - height) / 2
        text: "▾"
        color: seletor.popup.visible ? Tema.destaque : Tema.textoSuave
        font.family: Tema.fonte
        font.pixelSize: Tema.fonteBase
        rotation: seletor.popup.visible ? 180 : 0
        Behavior on rotation { NumberAnimation { duration: Tema.duracaoTroca } }
    }

    background: Rectangle {
        implicitWidth: 160                 // largura mínima; cresce com o texto mais largo
        radius: Tema.raioPequeno
        color: seletor.down ? Tema.superficieAlt
             : seletor.hovered ? Tema.realce(Tema.superficie, 0.5) : Tema.superficie
        border.width: 1
        border.color: seletor.popup.visible || seletor.visualFocus ? Tema.destaque : Tema.borda
        Behavior on color { ColorAnimation { duration: Tema.duracaoTroca } }
        Behavior on border.color { ColorAnimation { duration: Tema.duracaoTroca } }
    }

    delegate: ItemDelegate {
        id: opcao
        required property int index

        width: ListView.view ? ListView.view.width : seletor.width
        height: Tema.alturaControle
        leftPadding: 12
        rightPadding: 12
        hoverEnabled: true
        highlighted: seletor.highlightedIndex === index

        contentItem: Text {
            text: seletor.textAt(opcao.index)
            font.family: Tema.fonte
            font.pixelSize: Tema.fonteBase
            font.weight: seletor.currentIndex === opcao.index ? Font.DemiBold : Font.Normal
            color: seletor.currentIndex === opcao.index ? Tema.destaqueForte : Tema.texto
            verticalAlignment: Text.AlignVCenter
            elide: Text.ElideRight
        }

        background: Rectangle {
            radius: Tema.raioPequeno - 2
            color: opcao.highlighted || opcao.hovered ? Tema.superficieAlt : Tema.transparente
        }
    }

    popup: Popup {
        y: seletor.height + 4
        width: seletor.width
        implicitHeight: Math.min(contentItem.implicitHeight + topPadding + bottomPadding, 320)
        padding: 4

        contentItem: ListView {
            clip: true
            implicitHeight: contentHeight
            model: seletor.popup.visible ? seletor.delegateModel : null
            currentIndex: seletor.highlightedIndex
            ScrollIndicator.vertical: ScrollIndicator {}
        }

        background: Rectangle {
            radius: Tema.raioPequeno
            color: Tema.superficie
            border.width: 1
            border.color: Tema.borda

            // Sombra também no escuro: a lista fica por cima de outros cartões.
            RectangularShadow {
                z: -1
                anchors.fill: parent
                radius: parent.radius
                offset.y: 4
                blur: 16
                color: Tema.sombra
            }
        }
    }
}
