pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)

// Página "Códigos IR": grava o código do controle remoto de cada comando, por
// sala ("Todas as salas (padrão)" vale para quem não tem código próprio).
// Mostra quantos códigos o comando já tem, lê um novo e apaga o último ou todos.
Item {
    id: pagina

    required property var estado

    property int contagemAtual: 0
    // Quantos códigos o padrão tem para o comando (a sala usa esses se não tiver os dela).
    property int contagemPadrao: 0

    // Salas da lista; vêm do estado comum (Main). Os códigos são guardados por sala.
    readonly property var salas: estado.nomesDaLista
    readonly property string kPadrao: "_padrao"
    readonly property string salaAtual: comboSala.currentValue !== undefined ? comboSala.currentValue : kPadrao
    readonly property string nomeSalaAtual: salaAtual === kPadrao ? "todas as salas" : salaAtual
    // Rótulo curto para o botão: "Apagar todos de CI103" / "Apagar todos do padrão".
    readonly property string rotuloApagarTodos: salaAtual === kPadrao ? "Apagar todos do padrão" : "Apagar todos de " + salaAtual

    // Sala e comando de quando o popup de apagar foi aberto: o texto e a ação
    // usam estes, mesmo que a lista de salas seja refeita com o popup aberto.
    property string salaDoPopup: kPadrao
    property string comandoDoPopup: ""
    property string comandoDoPopupTexto: ""
    readonly property string nomeDoPopup: salaDoPopup === kPadrao ? "no padrão" : "de " + salaDoPopup

    // Trava curta depois de confirmar uma exclusão: um duplo clique em "Sim,
    // apagar" não cai no botão que fica embaixo do popup.
    Timer { id: trava; interval: 400 }

    // Espera do código do controle (some quando o código chega ou em 15 s).
    property string aguardando: ""
    Timer { id: timerAguardando; interval: 15000; onTriggered: pagina.aguardando = "" }

    // Sala escolhida pelo usuário: volta a ser selecionada quando a lista é refeita.
    property string salaEscolhida: kPadrao

    ListModel { id: salasModel }

    // A página fica viva: refaz o seletor quando a lista de salas muda.
    function montarSalas() {
        salasModel.clear()
        salasModel.append({ text: "Todas as salas (padrão)", value: kPadrao })
        for (let i = 0; i < salas.length; i++)
            salasModel.append({ text: salas[i], value: salas[i] })
        let indice = comboSala.indexOfValue(salaEscolhida)
        comboSala.currentIndex = indice >= 0 ? indice : 0
    }

    onSalasChanged: montarSalas()

    // Recontagem quando a sala muda. Fica em salaAtual (e não no
    // onCurrentValueChanged do seletor) para ler a sala já atualizada: quando a
    // lista é refeita, o handler do seletor podia rodar antes do binding de
    // salaAtual e contar a sala anterior.
    onSalaAtualChanged: atualizarContagem()

    Component.onCompleted: {
        montarSalas()
        atualizarContagem()
    }

    function atualizarContagem() {
        if (saveData && typeof saveData.get_command_count === "function") {
            contagemAtual = saveData.get_command_count(salaAtual, comboComando.currentValue)
            contagemPadrao = saveData.get_command_count(kPadrao, comboComando.currentValue)
        } else {
            contagemAtual = 0;
            contagemPadrao = 0;
        }
    }

    // Código novo gravado (ou apagado): o C++ avisa e o contador é refeito.
    Connections {
        target: saveData

        function onCodes_size_changed() {
            pagina.atualizarContagem()
            pagina.aguardando = ""
            timerAguardando.stop()
        }
    }

    ListModel {
        id: comandosModel
        ListElement { text: "Ligar"; value: "Ligar" }
        ListElement { text: "Desligar"; value: "Desligar" }
        ListElement { text: "16°C"; value: "16" }
        ListElement { text: "17°C"; value: "17" }
        ListElement { text: "18°C"; value: "18" }
        ListElement { text: "19°C"; value: "19" }
        ListElement { text: "20°C"; value: "20" }
        ListElement { text: "21°C"; value: "21" }
        ListElement { text: "22°C"; value: "22" }
        ListElement { text: "23°C"; value: "23" }
        ListElement { text: "24°C"; value: "24" }
        ListElement { text: "25°C"; value: "25" }
        ListElement { text: "26°C"; value: "26" }
        ListElement { text: "27°C"; value: "27" }
        ListElement { text: "28°C"; value: "28" }
        ListElement { text: "29°C"; value: "29" }
        ListElement { text: "30°C"; value: "30" }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: Tema.espaco

        // ---- Título ----
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 2

            Text {
                text: "Códigos IR"
                color: Tema.texto
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteTitulo
                font.weight: Font.Bold
                Accessible.role: Accessible.Heading
            }
            Text {
                Layout.fillWidth: true
                text: "Grave o código do controle remoto para cada comando. Uma sala sem código próprio usa o padrão."
                color: Tema.textoSuave
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase
                wrapMode: Text.WordWrap
            }
        }

        // ---- Formulário ----
        Cartao {
            Layout.preferredWidth: Math.min(560, parent.width)
            Layout.alignment: Qt.AlignLeft | Qt.AlignTop
            implicitHeight: formulario.implicitHeight + 2 * 20

            ColumnLayout {
                id: formulario
                anchors.fill: parent
                anchors.margins: 20
                spacing: 12

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        text: "Sala (cada ar pode ter os seus códigos)"
                        color: Tema.textoSuave
                        font.family: Tema.fonte
                        font.pixelSize: Tema.fontePequena
                    }
                    Seletor {
                        id: comboSala
                        Layout.fillWidth: true
                        Accessible.name: "Sala dos códigos"
                        model: salasModel
                        textRole: "text"
                        valueRole: "value"

                        // (a contagem é refeita pelo onSalaAtualChanged da página)
                        onActivated: pagina.salaEscolhida = currentValue
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 4
                    Text {
                        text: "Comando a gravar"
                        color: Tema.textoSuave
                        font.family: Tema.fonte
                        font.pixelSize: Tema.fontePequena
                    }
                    Seletor {
                        id: comboComando
                        Layout.fillWidth: true
                        Accessible.name: "Comando a gravar"
                        model: comandosModel
                        textRole: "text"
                        valueRole: "value"

                        onCurrentValueChanged: pagina.atualizarContagem()
                        Component.onCompleted: pagina.atualizarContagem()
                    }
                }

                // Contador de códigos do comando
                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    implicitHeight: 52
                    radius: Tema.raioPequeno
                    color: Tema.superficieAlt
                    Behavior on color { ColorAnimation { duration: Tema.duracaoTroca } }

                    Accessible.role: Accessible.StaticText
                    Accessible.name: textoContagem.text + " " + pagina.contagemAtual

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 14
                        anchors.rightMargin: 12
                        spacing: 10

                        Text {
                            id: textoContagem
                            Layout.fillWidth: true
                            // Sala sem código próprio usa o do padrão: avisa para não parecer vazio.
                            text: (pagina.salaAtual !== pagina.kPadrao && pagina.contagemAtual === 0 && pagina.contagemPadrao > 0)
                                  ? "Sem código próprio (usa o padrão):"
                                  : "Códigos registrados para este comando:"
                            color: Tema.texto
                            font.family: Tema.fonte
                            font.pixelSize: Tema.fonteBase
                            elide: Text.ElideRight
                        }

                        Rectangle {
                            Layout.preferredWidth: Math.max(30, textoNumero.implicitWidth + 14)
                            Layout.preferredHeight: 30
                            radius: 15
                            color: pagina.contagemAtual > 0 ? Tema.destaque : Tema.bordaForte
                            Behavior on color { ColorAnimation { duration: 200 } }

                            Text {
                                id: textoNumero
                                anchors.centerIn: parent
                                text: pagina.contagemAtual
                                color: pagina.contagemAtual > 0 ? Tema.textoSobreDestaque : Tema.texto
                                font.family: Tema.fonte
                                font.pixelSize: Tema.fonteBase
                                font.weight: Font.Bold
                            }
                        }
                    }
                }

                Botao {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    tipo: "primario"
                    text: "📡  Ler código do controle"
                    Accessible.name: "Ler o código do controle para " + comboComando.currentText
                                     + " de " + pagina.nomeSalaAtual

                    onClicked: {
                        let comandoEscolhido = comboComando.currentValue
                        receiveData.set_waited_command(pagina.salaAtual, comandoEscolhido)
                        sendData.require_ir_read()
                        console.log("Iniciando processo de gravação para:", pagina.salaAtual, comandoEscolhido)
                        pagina.aguardando = comboComando.currentText + " · " + (pagina.salaAtual === pagina.kPadrao ? "padrão" : pagina.salaAtual)
                        timerAguardando.restart()
                    }
                }

                Text {
                    Layout.fillWidth: true
                    visible: pagina.aguardando !== ""
                    text: "Aguardando o controle: " + pagina.aguardando + "…"
                    color: Tema.destaque
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fontePequena
                    font.weight: Font.DemiBold
                    wrapMode: Text.WordWrap
                    Accessible.role: Accessible.StaticText
                }

                Text {
                    Layout.fillWidth: true
                    text: "Depois de clicar, aperte o botão do comando no controle remoto."
                    color: Tema.textoSuave
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fontePequena
                    wrapMode: Text.WordWrap
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.topMargin: 4
                    implicitHeight: 1
                    color: Tema.borda
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 10

                    // Só dá para desfazer quando o comando tem código nesta sala.
                    Botao {
                        Layout.fillWidth: true
                        tipo: "secundario"
                        text: pagina.contagemAtual > 0 ? "↩  Apagar último de " + comboComando.currentText
                                                       : "↩  Apagar último código"
                        enabled: pagina.contagemAtual > 0 && !trava.running
                        onClicked: {
                            pagina.salaDoPopup = pagina.salaAtual
                            pagina.comandoDoPopup = comboComando.currentValue
                            pagina.comandoDoPopupTexto = comboComando.currentText
                            popupApagarUltimo.open()
                        }
                    }

                    Botao {
                        Layout.fillWidth: true
                        tipo: "perigo"
                        text: "🗑  " + pagina.rotuloApagarTodos
                        enabled: !trava.running
                        Accessible.name: pagina.salaAtual === pagina.kPadrao
                                         ? "Apagar todos os códigos de todos os comandos do padrão"
                                         : "Apagar todos os códigos de todos os comandos de " + pagina.salaAtual
                        onClicked: {
                            pagina.salaDoPopup = pagina.salaAtual
                            popupApagar.open()
                        }
                    }
                }
            }
        }

        Item { Layout.fillHeight: true }
    }

    // --- Confirmação: apagar todos os códigos da sala ---
    Popup {
        id: popupApagar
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
                text: "⚠️ Atenção"
                color: Tema.perigo
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase + 3
                font.weight: Font.Bold
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                text: pagina.salaDoPopup === pagina.kPadrao
                      ? "Tem certeza que deseja apagar todos os códigos padrão (usados pelas salas sem código próprio)? Os códigos próprios de cada sala não serão apagados. Essa ação não pode ser desfeita."
                      : "Tem certeza que deseja apagar todos os códigos de todos os comandos de " + pagina.salaDoPopup + "? Essa ação não pode ser desfeita."
                color: Tema.texto
                wrapMode: Text.WordWrap
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 12

                Botao {
                    tipo: "secundario"
                    text: "Cancelar"
                    onClicked: popupApagar.close()
                }

                Botao {
                    tipo: "perigo"
                    text: "Sim, apagar"
                    onClicked: {
                        trava.restart()
                        saveData.delete_all_data(pagina.salaDoPopup);
                        // O contador é refeito sozinho pelo onCodes_size_changed.
                        popupApagar.close()
                    }
                }
            }
        }
    }

    // --- Confirmação: apagar o último código do comando ---
    Popup {
        id: popupApagarUltimo
        anchors.centerIn: Overlay.overlay
        width: 380
        padding: 24
        modal: true
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            color: Tema.superficie
            radius: Tema.raio
            border.color: Tema.aviso
            border.width: 2
        }

        contentItem: ColumnLayout {
            spacing: 14

            Text {
                text: "↩ Desfazer leitura"
                color: Tema.aviso
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase + 3
                font.weight: Font.Bold
                Layout.alignment: Qt.AlignHCenter
            }

            Text {
                text: "Deseja apagar apenas o último código gravado para " + pagina.comandoDoPopupTexto + " " + pagina.nomeDoPopup + "?"
                color: Tema.texto
                wrapMode: Text.WordWrap
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase
                horizontalAlignment: Text.AlignHCenter
                Layout.fillWidth: true
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 12

                Botao {
                    tipo: "secundario"
                    text: "Cancelar"
                    onClicked: popupApagarUltimo.close()
                }

                Botao {
                    tipo: "perigo"
                    text: "Sim, apagar"
                    onClicked: {
                        trava.restart()
                        saveData.delete_data(pagina.salaDoPopup, pagina.comandoDoPopup)
                        popupApagarUltimo.close()
                    }
                }
            }
        }
    }
}
