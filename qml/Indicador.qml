import QtQuick
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Indicador da faixa do topo: rótulo pequeno em maiúsculas, valor grande e,
// opcionalmente, um detalhe ao lado do valor (ex.: valor "2", detalhe "/ 3").
Cartao {
    id: indicador

    property string rotulo: ""
    property string valor: ""
    property string detalhe: ""
    property color corValor: Tema.texto

    // Largura natural vem do rótulo e da linha do valor (não da Column, cujo
    // rótulo acompanha a largura do cartão: evitaria laço de binding).
    implicitWidth: Math.max(180, Math.max(textoRotulo.implicitWidth, linhaValor.implicitWidth)
                                 + 2 * Tema.espaco)
    implicitHeight: coluna.implicitHeight + 2 * Tema.espaco

    Accessible.role: Accessible.StaticText
    Accessible.name: rotulo + ": " + valor + (detalhe ? " " + detalhe : "")

    Column {
        id: coluna
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: Tema.espaco
        anchors.rightMargin: Tema.espaco
        spacing: 4

        Text {
            id: textoRotulo
            width: parent.width
            text: indicador.rotulo.toUpperCase()
            color: Tema.textoSuave
            font.family: Tema.fonte
            font.pixelSize: Tema.fontePequena
            font.weight: Font.DemiBold
            font.letterSpacing: 0.6
            elide: Text.ElideRight
        }

        Row {
            id: linhaValor
            spacing: 6

            Text {
                id: textoValor
                text: indicador.valor
                color: indicador.corValor
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteTitulo + 6
                font.weight: Font.Bold
            }

            Text {
                visible: indicador.detalhe !== ""
                text: indicador.detalhe
                color: Tema.textoSuave
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase
                anchors.baseline: textoValor.baseline
            }
        }
    }
}
