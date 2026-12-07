import QtQuick

// Estado das salas, comum a todas as páginas (não desenha nada).
// É o dono da lista de salas e de toda a lógica que antes ficava na
// TelaLista.qml: quem acrescenta salas (nó que se anunciou, sala que apareceu
// na malha, status_update), a reversão quando a entrega falha, renomear,
// sincronizar, importar do SACI e as regras de automação.
// O Main cria um só (id: estadoSalas) e passa para as páginas.
Item {
    id: estado

    // Começa vazia: as salas entram pelas placas da malha e pelo SACI.
    // Campos de cada linha: name, status ("Ligado"/"Desligado"), targetTemp
    // (texto, ex. "22"), temAgendamento e agendamentos (mantidos como antes;
    // as páginas usam `regras` para as automações).
    property ListModel modelo: ListModel {}

    // agendamentos.json inteiro: { "LAB-01": [ {dia, hora, acao, temp}, ... ] }
    property var regras: ({})

    // Tempo (ms) do último comando confirmado com Ack; -1 = nenhum ainda.
    property int ultimoRttMs: -1

    // A porta da ponte está aberta? (vem de receiveData.conexaoMudou)
    property bool portaAberta: false

    // Nomes das salas na ordem da lista. Só muda quando a lista de nomes muda
    // (não a cada status), para quem monta seletores com as salas.
    property var nomesDaLista: []

    // Sobe a cada mudança no modelo (sala nova, status, temperatura, limpeza).
    // Serve de dependência para bindings que leem o modelo por funções.
    property int revisao: 0

    // Último estado que o próprio nó informou (status_update) para cada sala:
    // { "LAB-01": { status: "Ligado", temp: "22" } }. A tela muda o botão e a
    // temperatura na hora do clique; se a entrega falhar, volta para este estado.
    property var estadoConfirmado: ({})

    // ------------------------------------------------------------------
    // Leitura
    // ------------------------------------------------------------------

    function nomes() {
        let lista = []
        for (let i = 0; i < modelo.count; i++) lista.push(modelo.get(i).name)
        return lista
    }

    function statuses() {
        let lista = []
        for (let i = 0; i < modelo.count; i++) lista.push(modelo.get(i).status)
        return lista
    }

    function indiceDe(nome) {
        for (let i = 0; i < modelo.count; i++) {
            if (modelo.get(i).name === nome) return i
        }
        return -1
    }

    // Posição da sala na malha: "sem_info" (sem topologia ou nós sem nome),
    // "conectada" ou "desconectada". Só "desconectada" apaga o cartão.
    function estadoMalhaDaSala(nome) {
        if (typeof estadoMalha === "undefined" || !estadoMalha.temTopologia) return "sem_info"
        if (estadoMalha.salasConectadas.indexOf(nome) >= 0) return "conectada"
        return estadoMalha.haNosSemNome ? "sem_info" : "desconectada"
    }

    // ------------------------------------------------------------------
    // Lista de salas
    // ------------------------------------------------------------------

    // Acrescenta a sala à lista se ainda não estiver nela.
    function adicionarSala(nome) {
        for (var i = 0; i < modelo.count; i++) {
            if (modelo.get(i).name === nome) return
        }
        modelo.append({
            "name": nome,
            "status": "Desligado",
            "targetTemp": "22",
            "temAgendamento": false,
            "agendamentos": "[]"
        })
    }

    // Limpa a lista e pede os nomes de novo à malha, 1,5 s depois (dá tempo de
    // o nó trocar de nome ou de o SACI terminar). É o refreshTimer de antes.
    function atualizarLista() {
        refreshTimer.start()
    }

    // Botão 🔄: o mesmo, sem esperar (como o 🔄 da tela antiga).
    function atualizarAgora() {
        modelo.clear()
        if (typeof sendData !== "undefined") sendData.requireEspsId()
    }

    function guardarEstadoConfirmado(idEsp, status, temp) {
        let copia = Object.assign({}, estadoConfirmado)
        copia[idEsp] = { status: status, temp: temp }
        estadoConfirmado = copia
    }

    // ------------------------------------------------------------------
    // Comandos
    // ------------------------------------------------------------------

    // Muda o botão na hora e manda o comando; se o nó não confirmar,
    // onDeliveryFailed desfaz.
    function ligarDesligar(nome) {
        let i = indiceDe(nome)
        if (i < 0) return
        let novoStatus = (modelo.get(i).status === "Ligado") ? "Desligado" : "Ligado"
        // Com a porta fechada nenhum Ack nem falha de entrega vai chegar para
        // desfazer a mudança: o cartão fica como está e o envio mostra o erro.
        if (portaAberta)
            modelo.setProperty(i, "status", novoStatus)
        if (typeof sendData !== "undefined") sendData.send_command_status(nome, novoStatus)
    }

    // Só a tela (o −/+ chama a cada clique); o envio é enviarTemperatura,
    // disparado pelo debounce do cartão.
    function definirTemperatura(nome, temp) {
        let i = indiceDe(nome)
        if (i < 0 || !portaAberta) return   // porta fechada: não mexe no cartão
        modelo.setProperty(i, "targetTemp", temp.toString())
    }

    function enviarTemperatura(nome) {
        let i = indiceDe(nome)
        if (i < 0) return
        if (typeof sendData !== "undefined") sendData.send_command_temp(nome, modelo.get(i).targetTemp)
    }

    // Change_ID no nó; a lista é refeita 1,5 s depois com o nome novo.
    // As regras continuam no nome antigo (comportamento de antes).
    function renomearSala(antigo, novo) {
        if (typeof sendData !== "undefined") sendData.require_espID_change(antigo, novo)
        if (typeof sendData === "undefined") {
            let i = indiceDe(antigo)
            if (i >= 0) modelo.setProperty(i, "name", novo)
        }
        refreshTimer.start()
    }

    function sincronizar() {
        console.log("Iniciando envio dos horários programados...")
        if (typeof sendData !== "undefined") {
            // Os códigos IR vão para as salas com placa na malha, tenham
            // agendamento ou não. Se a malha ainda não diz o nome de todos
            // os nós (sem topologia, ou ponte antiga sem "nomes"), vão para
            // todas as salas da lista.
            let salas = []
            if (typeof estadoMalha !== "undefined" && estadoMalha.temTopologia
                    && !estadoMalha.haNosSemNome) {
                salas = estadoMalha.salasConectadas
            } else {
                for (let i = 0; i < modelo.count; i++) salas.push(modelo.get(i).name)
            }
            sendData.sinc_esp_data(salas)
        }
    }

    function importarSaci() {
        console.log("Executando parser de salas via script python assíncrono...")
        if (typeof saveData !== "undefined") {
            saveData.importar_saci("CI", 22)
        } else {
            refreshTimer.start()
        }
    }

    // ------------------------------------------------------------------
    // Regras de automação (agendamentos.json)
    // ------------------------------------------------------------------

    function recarregarRegras() {
        if (typeof saveData === "undefined") return
        try {
            let lidas = JSON.parse(saveData.obter_todas_regras())
            regras = (lidas && typeof lidas === "object") ? lidas : ({})
        } catch (e) {
            console.log("Não consegui ler as regras:", e)
            regras = ({})
        }
    }

    function adicionarRegra(sala, dia, hora, acao, temp) {
        if (typeof saveData !== "undefined") saveData.adicionar_regra(sala, hora, acao, temp, dia)
        recarregarRegras()
    }

    function removerRegra(sala, indice) {
        if (typeof saveData !== "undefined") saveData.remover_regra(sala, indice)
        recarregarRegras()
    }

    Component.onCompleted: recarregarRegras()

    // ------------------------------------------------------------------
    // Acompanhamento do modelo (revisao / nomesDaLista)
    // ------------------------------------------------------------------

    function _modeloMudou() {
        revisao++
        let atuais = nomes()
        if (atuais.join("\n") !== nomesDaLista.join("\n")) nomesDaLista = atuais
    }

    Connections {
        target: estado.modelo
        function onCountChanged() { estado._modeloMudou() }
        function onDataChanged() { estado._modeloMudou() }
    }

    // ------------------------------------------------------------------
    // Timers e sinais do C++
    // ------------------------------------------------------------------

    Timer {
        id: refreshTimer
        interval: 1500
        repeat: false
        onTriggered: estado.atualizarAgora()
    }

    // Monitora o sinal de conclusão do Python para recarregar as salas e as regras.
    Connections {
        target: (typeof saveData !== "undefined") ? saveData : null
        ignoreUnknownSignals: true
        function onAgendamentos_atualizados() {
            console.log("Interface atualizada com os novos dados estruturados do SACI!");
            estado.atualizarLista()
            estado.recarregarRegras()
        }
    }

    Connections {
        target: (typeof sendData !== "undefined") ? sendData : null
        ignoreUnknownSignals: true

        // Tarefa 2: o nó não confirmou o comando. O aviso de erro é mostrado pelo
        // Main.qml; aqui só desfazemos o que o clique mudou na tela.
        function onDeliveryFailed(idEsp, command) {
            for (var i = 0; i < estado.modelo.count; i++) {
                if (estado.modelo.get(i).name !== idEsp) continue
                let conhecido = estado.estadoConfirmado[idEsp]
                if (conhecido) {
                    estado.modelo.setProperty(i, "status", conhecido.status)
                    estado.modelo.setProperty(i, "targetTemp", conhecido.temp)
                } else if (command === "Ligar" || command === "Desligar") {
                    // Sem estado conhecido: desfaz só o liga/desliga que falhou.
                    estado.modelo.setProperty(i, "status", command === "Ligar" ? "Desligado" : "Ligado")
                }
                return
            }
        }

        // Tarefa 2: o nó confirmou (Ack); o tempo vai para o indicador "Último comando".
        function onDeliveryConfirmed(idEsp, command, rttMs) {
            estado.ultimoRttMs = rttMs
        }
    }

    // Sala que apareceu na árvore da malha e ainda não está na lista.
    Connections {
        target: (typeof estadoMalha !== "undefined") ? estadoMalha : null
        ignoreUnknownSignals: true
        function onSalaApareceu(nome) { estado.adicionarSala(nome) }
    }

    Connections {
        target: (typeof receiveData !== "undefined") ? receiveData : null
        ignoreUnknownSignals: true
        function onNewDeviceDetected(idEsp) { estado.adicionarSala(idEsp) }

        function onConexaoMudou(aberta) {
            estado.portaAberta = aberta
            if (!aberta)
                estado.ultimoRttMs = -1   // "Último comando" volta ao vazio
        }

        // Estado real informado pelo nó depois de executar um comando.
        function onStatusUpdated(idEsp, status, temp) {
            estado.guardarEstadoConfirmado(idEsp, status, temp.toString())
            for (var i = 0; i < estado.modelo.count; i++) {
                if (estado.modelo.get(i).name === idEsp) {
                    estado.modelo.setProperty(i, "status", status)
                    estado.modelo.setProperty(i, "targetTemp", temp.toString())
                    return
                }
            }
            estado.modelo.append({
                "name": idEsp,
                "status": status,
                "targetTemp": temp.toString(),
                "temAgendamento": false,
                "agendamentos": "[]"
            })
        }
    }
}
