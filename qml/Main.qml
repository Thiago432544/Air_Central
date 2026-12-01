import QtQuick 2.15
import QtQuick.Controls 2.15
import QtQuick.Layouts 1.15

ApplicationWindow {
    visible: true
    width: 750
    height: 550
    title: "Central"
    color: "#f4f4f4"

    Image {
            source: "icon.svg"
            width: 40
            height: 40
            fillMode: Image.PreserveAspectFit
    }

    StackView {
        id: stackView
        anchors.fill: parent

        // Define qual tela aparece primeiro (seu código atual)
        initialItem: "TelaLista.qml"
    }

    Connections {
            target: sendData

            function onErrorOccurred(errorMessage) {
                textoErro.text = errorMessage
                popupErro.open()
            }

            // Tarefa 2: o nó não confirmou o comando depois de todas as tentativas.
            function onDeliveryFailed(idEsp, command) {
                textoErro.text = "Sem confirmação de \"" + idEsp + "\" para \"" + command
                               + "\" depois de 3 tentativas. O comando pode não ter sido executado."
                popupErro.open()
            }
        }

        Popup {
            id: popupErro
            anchors.centerIn: parent
            width: 300
            height: 200
            modal: true
            focus: true
            closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

            background: Rectangle {
                color: "white"
                radius: 10
                border.color: "#dc3545"
                border.width: 2
            }

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 15
                spacing: 10

                Text {
                    text: "⚠️ Erro de Conexão"
                    font.bold: true
                    font.pixelSize: 16
                    color: "#dc3545"
                    Layout.alignment: Qt.AlignHCenter
                }

                Text {
                    id: textoErro
                    text: "Mensagem de erro aqui"
                    wrapMode: Text.WordWrap
                    font.pixelSize: 14
                    Layout.fillWidth: true
                    Layout.alignment: Qt.AlignHCenter
                    horizontalAlignment: Text.AlignHCenter
                }

                Button {
                    text: "Ok, entendi"
                    Layout.alignment: Qt.AlignHCenter
                    onClicked: popupErro.close()
                }
            }
        }
}
