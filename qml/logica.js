.pragma library

// Lógica pura da UI (sem acesso a objetos C++): próxima automação,
// lista plana de regras e contadores.

// Índice = Date.getDay() (igual ao tm_wday do nó).
var DIAS = ["Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sab"]

// Ordem de exibição na lista de regras.
var ORDEM_LISTA = ["Seg", "Ter", "Qua", "Qui", "Sex", "Sab", "Dom"]

function textoRegra(regra) {
    if (regra.acao === "Desligar")
        return "Desligar"
    return regra.acao + " " + regra.temp + "°"
}

// Converte "HH:mm" em minutos desde 00:00; -1 se inválido.
function minutosDaHora(hora) {
    var m = /^(\d{1,2}):(\d{2})$/.exec(String(hora))
    if (!m)
        return -1
    var h = parseInt(m[1], 10)
    var min = parseInt(m[2], 10)
    if (h > 23 || min > 59)
        return -1
    return h * 60 + min
}

// Primeira ocorrência estritamente depois do minuto de `agora`.
// Retorna {regra, quando: Date} ou null.
function proximaOcorrencia(regras, agora) {
    if (!regras)
        return null
    var base = new Date(agora.getFullYear(), agora.getMonth(), agora.getDate(),
                        agora.getHours(), agora.getMinutes())
    var melhor = null
    for (var i = 0; i < regras.length; i++) {
        var r = regras[i]
        var dia = DIAS.indexOf(r.dia)
        var mins = minutosDaHora(r.hora)
        if (dia < 0 || mins < 0)
            continue
        var offset = (dia - base.getDay() + 7) % 7
        var quando = new Date(base.getFullYear(), base.getMonth(), base.getDate() + offset,
                              Math.floor(mins / 60), mins % 60)
        if (quando.getTime() <= base.getTime())
            quando = new Date(base.getFullYear(), base.getMonth(), base.getDate() + offset + 7,
                              Math.floor(mins / 60), mins % 60)
        if (melhor === null || quando.getTime() < melhor.quando.getTime())
            melhor = { regra: r, quando: quando }
    }
    return melhor
}

function textoProxima(regras, agora) {
    var p = proximaOcorrencia(regras, agora)
    if (!p)
        return "sem automações"
    return "próxima: " + p.regra.dia + " " + p.regra.hora + " · " + textoRegra(p.regra)
}

// Lista plana de {sala, indice, dia, hora, acao, temp, foraDaLista},
// ordenada por dia (Seg..Dom), hora e sala. Não altera as entradas.
function listarTodas(regrasPorSala, salasDaLista) {
    var lista = salasDaLista || []
    var saida = []
    for (var sala in (regrasPorSala || {})) {
        var regras = regrasPorSala[sala] || []
        for (var i = 0; i < regras.length; i++) {
            var r = regras[i]
            saida.push({
                sala: sala,
                indice: i,
                dia: r.dia,
                hora: r.hora,
                acao: r.acao,
                temp: r.temp,
                foraDaLista: lista.indexOf(sala) < 0
            })
        }
    }
    function chaveDia(d) {
        var k = ORDEM_LISTA.indexOf(d)
        return k < 0 ? ORDEM_LISTA.length : k
    }
    saida.sort(function (a, b) {
        var d = chaveDia(a.dia) - chaveDia(b.dia)
        if (d !== 0)
            return d
        if (a.hora !== b.hora)
            return a.hora < b.hora ? -1 : 1
        if (a.sala !== b.sala)
            return a.sala < b.sala ? -1 : 1
        return a.indice - b.indice
    })
    return saida
}

// Milissegundos até a próxima virada de minuto (com uma folga de 200 ms para o
// timer nunca acordar antes dela). Sempre entre 200 e 60200.
function msAteProximoMinuto(agoraMs) {
    return 60000 - (agoraMs % 60000) + 200
}

function contarNaMalha(nomesDaLista, salasConectadas) {
    var conectadas = salasConectadas || []
    var n = 0
    for (var i = 0; i < (nomesDaLista || []).length; i++)
        if (conectadas.indexOf(nomesDaLista[i]) >= 0)
            n++
    return n
}

function contarLigadas(statuses) {
    var n = 0
    for (var i = 0; i < (statuses || []).length; i++)
        if (statuses[i] === "Ligado")
            n++
    return n
}
