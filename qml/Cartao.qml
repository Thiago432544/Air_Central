import QtQuick
import QtQuick.Effects
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Cartão: superfície com borda fina, cantos arredondados e sombra leve
// (só no modo claro; no escuro a borda já separa do fundo).
// Os filhos ficam por cima; use margens de Tema.espaco por dentro.
Rectangle {
    id: cartao

    color: Tema.superficie
    radius: Tema.raio
    border.width: 1
    border.color: Tema.borda

    Behavior on color { ColorAnimation { duration: Tema.duracaoTroca } }
    Behavior on border.color { ColorAnimation { duration: Tema.duracaoTroca } }

    RectangularShadow {
        z: -1                        // atrás do próprio cartão
        anchors.fill: parent
        radius: cartao.radius
        offset.y: 1
        blur: 6
        color: Tema.sombra
        visible: !Tema.escuro && cartao.color.a > 0
    }
}
