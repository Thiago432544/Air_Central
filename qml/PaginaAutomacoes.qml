pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import Central_Ar_Condicionado   // para enxergar o singleton Tema (os .qml estão na subpasta qml/)
import "logica.js" as Logica

// Página "Automações": regras de horário de todas as salas. Filtro por sala,
// formulário para adicionar e lista com botão de apagar. Só lê o EstadoSalas
// e chama as funções dele (adicionarRegra / removerRegra).
Item {
    id: pagina

    required property var estado

    // Sala mostrada na lista ("" = todas). O Main define ao abrir pelo ⏱ de um cartão.
    property string salaFiltro: ""

    readonly property var salasDoFiltro: ["Todas as salas"].concat(estado.nomesDaLista)

    // Todas as regras (inclusive de salas que saíram da lista), já filtradas.
    readonly property var regrasVisiveis: {
        let todas = Logica.listarTodas(estado.regras, estado.nomesDaLista)
        if (salaFiltro === "")
            return todas
        return todas.filter(r => r.sala === salaFiltro)
    }

    // Sala do formulário e a escolha guardada pelo nome (a lista de salas pode
    // ser refeita a qualquer hora e o ComboBox voltaria para a primeira).
    readonly property string salaForm: seletorSala.currentIndex >= 0
        ? seletorSala.currentText : ""
    property string salaEscolhida: ""
    readonly property bool ligar: seletorAcao.currentIndex === 0

    // Trava curta depois de apagar/adicionar: um duplo clique não repete a ação
    // (a lista é refeita e a regra seguinte passaria para baixo do mouse).
    Timer { id: trava; interval: 400 }

    function selecionarSalaForm(nome) {
        salaEscolhida = nome
        let i = estado.nomesDaLista.indexOf(nome)
        if (i >= 0)
            seletorSala.currentIndex = i
    }

    // ⏱ de um cartão: filtra pela sala e põe a mesma sala no formulário
    // (funciona também quando o filtro já era essa sala).
    function irParaSala(sala) {
        salaFiltro = sala
        selecionarSalaForm(sala)
    }

    function doisDigitos(n) {
        return (n < 10 ? "0" : "") + n
    }

    function adicionar() {
        if (salaForm === "")
            return
        let hora = doisDigitos(seletorHora.currentIndex) + ":" + doisDigitos(seletorMinuto.currentIndex)
        let acao = ligar ? "Ligar" : "Desligar"
        // "--" é o que a tela antiga gravava para Desligar (a temperatura não vale).
        let temp = ligar ? String(16 + seletorTemp.currentIndex) : "--"
        trava.restart()
        estado.adicionarRegra(salaForm, Logica.ORDEM_LISTA[seletorDia.currentIndex], hora, acao, temp)
        // A regra nova tem de aparecer: se o filtro mostra outra sala, passa para a do formulário.
        if (salaFiltro !== "" && salaFiltro !== salaForm)
            salaFiltro = salaForm
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 24
        spacing: Tema.espaco

        // ---- Título e filtro ----
        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Text {
                text: "Automações"
                color: Tema.texto
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteTitulo
                font.weight: Font.Bold
                Accessible.role: Accessible.Heading
            }

            Item { Layout.fillWidth: true }

            Text {
                text: "Mostrar:"
                color: Tema.textoSuave
                font.family: Tema.fonte
                font.pixelSize: Tema.fonteBase
            }

            Seletor {
                id: filtro
                Layout.preferredWidth: 200
                Accessible.name: "Filtrar automações por sala"
                model: {
                    // Uma regra de sala fora da lista também pode ser filtrada.
                    let lista = pagina.salasDoFiltro
                    if (pagina.salaFiltro !== "" && lista.indexOf(pagina.salaFiltro) < 0)
                        lista = lista.concat([pagina.salaFiltro])
                    return lista
                }
                currentIndex: pagina.salaFiltro === "" ? 0 : Math.max(0, model.indexOf(pagina.salaFiltro))
                onActivated: (i) => {
                    pagina.salaFiltro = (i === 0 ? "" : model[i])
                    if (i > 0)
                        pagina.selecionarSalaForm(model[i])
                }
            }
        }

        // ---- Formulário ----
        Cartao {
            Layout.fillWidth: true
            implicitHeight: formulario.implicitHeight + 2 * Tema.espaco

            ColumnLayout {
                id: formulario
                anchors.fill: parent
                anchors.margins: Tema.espaco
                spacing: 12

                Text {
                    text: "Nova automação"
                    color: Tema.texto
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fonteBase + 1
                    font.weight: Font.DemiBold
                }

                RowLayout {
                    Layout.fillWidth: true
                    spacing: 12

                    ColumnLayout {
                        spacing: 4
                        Text { text: "Sala"; color: Tema.textoSuave; font.family: Tema.fonte; font.pixelSize: Tema.fontePequena }
                        Seletor {
                            id: seletorSala
                            Layout.preferredWidth: 170
                            Accessible.name: "Sala da automação"
                            model: pagina.estado.nomesDaLista
                            onActivated: pagina.salaEscolhida = currentText
                            // O ComboBox volta para a primeira sala quando o modelo muda.
                            onModelChanged: {
                                let i = pagina.estado.nomesDaLista.indexOf(pagina.salaEscolhida)
                                if (i >= 0)
                                    currentIndex = i
                            }
                        }
                    }

                    ColumnLayout {
                        spacing: 4
                        Text { text: "Dia"; color: Tema.textoSuave; font.family: Tema.fonte; font.pixelSize: Tema.fontePequena }
                        Seletor {
                            id: seletorDia
                            Layout.preferredWidth: 90
                            Accessible.name: "Dia da semana"
                            model: Logica.ORDEM_LISTA
                        }
                    }

                    ColumnLayout {
                        spacing: 4
                        Text { text: "Hora"; color: Tema.textoSuave; font.family: Tema.fonte; font.pixelSize: Tema.fontePequena }
                        Seletor {
                            id: seletorHora
                            Layout.preferredWidth: 80
                            Accessible.name: "Hora"
                            model: Array.from({ length: 24 }, (_, n) => pagina.doisDigitos(n))
                        }
                    }

                    ColumnLayout {
                        spacing: 4
                        Text { text: "Minuto"; color: Tema.textoSuave; font.family: Tema.fonte; font.pixelSize: Tema.fontePequena }
                        Seletor {
                            id: seletorMinuto
                            Layout.preferredWidth: 80
                            Accessible.name: "Minuto"
                            model: Array.from({ length: 60 }, (_, n) => pagina.doisDigitos(n))
                        }
                    }

                    ColumnLayout {
                        spacing: 4
                        Text { text: "Ação"; color: Tema.textoSuave; font.family: Tema.fonte; font.pixelSize: Tema.fontePequena }
                        Seletor {
                            id: seletorAcao
                            Layout.preferredWidth: 110
                            Accessible.name: "Ação"
                            model: ["Ligar", "Desligar"]
                        }
                    }

                    ColumnLayout {
                        visible: pagina.ligar
                        spacing: 4
                        Text { text: "Temperatura"; color: Tema.textoSuave; font.family: Tema.fonte; font.pixelSize: Tema.fontePequena }
                        Seletor {
                            id: seletorTemp
                            Layout.preferredWidth: 90
                            Accessible.name: "Temperatura"
                            model: Array.from({ length: 15 }, (_, n) => (16 + n) + "°")
                            currentIndex: 6   // 22°
                        }
                    }

                    Item { Layout.fillWidth: true }

                    Botao {
                        Layout.alignment: Qt.AlignBottom
                        tipo: "primario"
                        text: "Adicionar"
                        enabled: pagina.salaForm !== "" && !trava.running
                        onClicked: pagina.adicionar()
                    }
                }
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 12

            Text {
                Layout.fillWidth: true
                text: "Depois de mudar, toque em Sincronizar para enviar às placas."
                color: Tema.textoSuave
                font.family: Tema.fonte
                font.pixelSize: Tema.fontePequena
                wrapMode: Text.WordWrap
            }

            Botao {
                tipo: "secundario"
                text: "⏱  Sincronizar"
                Accessible.name: "Sincronizar horários e códigos com as salas"
                onClicked: pagina.estado.sincronizar()
            }
        }

        // ---- Lista ----
        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            ListView {
                id: lista
                anchors.fill: parent
                visible: count > 0
                clip: true
                spacing: 8
                model: pagina.regrasVisiveis
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar { policy: ScrollBar.AsNeeded }

                delegate: Cartao {
                    id: linhaRegra
                    required property var modelData

                    width: ListView.view.width - 12
                    implicitHeight: 52

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: Tema.espaco
                        anchors.rightMargin: 8
                        spacing: 12

                        Text {
                            Layout.preferredWidth: 40
                            text: linhaRegra.modelData.dia
                            color: Tema.textoSuave
                            font.family: Tema.fonte
                            font.pixelSize: Tema.fonteBase
                            font.weight: Font.DemiBold
                        }

                        Text {
                            Layout.preferredWidth: 56
                            text: linhaRegra.modelData.hora
                            color: Tema.texto
                            font.family: Tema.fonte
                            font.pixelSize: Tema.fonteBase + 2
                            font.weight: Font.Bold
                        }

                        Text {
                            Layout.preferredWidth: 150
                            text: linhaRegra.modelData.sala
                            color: Tema.texto
                            font.family: Tema.fonte
                            font.pixelSize: Tema.fonteBase
                            elide: Text.ElideRight
                        }

                        Text {
                            text: Logica.textoRegra(linhaRegra.modelData)
                            color: linhaRegra.modelData.acao === "Ligar" ? Tema.destaqueForte : Tema.textoSuave
                            font.family: Tema.fonte
                            font.pixelSize: Tema.fonteBase
                            font.weight: Font.Medium
                        }

                        Selo {
                            visible: linhaRegra.modelData.foraDaLista
                            texto: "sem placa na lista"
                            tipo: "neutro"
                        }

                        Item { Layout.fillWidth: true }

                        Botao {
                            tipo: "icone"
                            text: "🗑"
                            Accessible.name: "Apagar a automação de " + linhaRegra.modelData.sala
                                + " " + linhaRegra.modelData.dia + " " + linhaRegra.modelData.hora
                            enabled: !trava.running
                            onClicked: {
                                trava.restart()
                                pagina.estado.removerRegra(linhaRegra.modelData.sala,
                                                           linhaRegra.modelData.indice)
                            }
                        }
                    }
                }
            }

            // Estado vazio
            Cartao {
                visible: lista.count === 0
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
                    text: pagina.salaFiltro === "" ? "Nenhuma automação"
                        : "Nenhuma automação para " + pagina.salaFiltro
                    color: Tema.textoSuave
                    font.family: Tema.fonte
                    font.pixelSize: Tema.fonteBase + 1
                }
            }
        }
    }
}
