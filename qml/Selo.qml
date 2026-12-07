import QtQuick
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Selo em formato de pílula para estados curtos ("Ligado", "desconectado",
// "COM3 conectada"...). tipo: "sucesso" | "perigo" | "neutro" | "info".
// `ponto` mostra a bolinha colorida antes do texto.
Rectangle {
    id: selo

    property string texto: ""
    property string tipo: "neutro"
    property bool ponto: true

    readonly property color _corTexto: tipo === "sucesso" ? Tema.destaqueForte
                                     : tipo === "perigo"  ? Tema.perigoForte
                                     : tipo === "info"    ? Tema.infoForte
                                     : Tema.textoSuave
    readonly property color _corPonto: tipo === "sucesso" ? Tema.destaque
                                     : tipo === "perigo"  ? Tema.perigo
                                     : tipo === "info"    ? Tema.info
                                     : Tema.textoSuave

    implicitHeight: rotulo.implicitHeight + 8
    implicitWidth: linha.implicitWidth + 20
    radius: height / 2
    color: tipo === "sucesso" ? Tema.destaqueSuave
         : tipo === "perigo"  ? Tema.perigoSuave
         : tipo === "info"    ? Tema.infoSuave
         : Tema.superficieAlt

    Behavior on color { ColorAnimation { duration: Tema.duracaoTroca } }

    Accessible.role: Accessible.StaticText
    Accessible.name: texto

    Row {
        id: linha
        anchors.centerIn: parent
        spacing: 6

        Rectangle {
            visible: selo.ponto
            width: 7
            height: 7
            radius: 3.5
            anchors.verticalCenter: parent.verticalCenter
            color: selo._corPonto
        }

        Text {
            id: rotulo
            text: selo.texto
            color: selo._corTexto
            font.family: Tema.fonte
            font.pixelSize: Tema.fontePequena
            font.weight: Font.DemiBold
            anchors.verticalCenter: parent.verticalCenter
        }
    }
}
