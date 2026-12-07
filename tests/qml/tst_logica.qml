import QtQuick
import QtTest
import "../../qml/logica.js" as Logica

TestCase {
    name: "Logica"

    // domingo, 6 de dezembro de 2026
    function domingo(h, m) { return new Date(2026, 11, 6, h, m) }
    function regra(dia, hora, acao, temp) {
        return { dia: dia, hora: hora, acao: acao || "Ligar", temp: temp || "22" }
    }

    function test_textoRegra() {
        compare(Logica.textoRegra({ acao: "Ligar", temp: "22" }), "Ligar 22°")
        compare(Logica.textoRegra({ acao: "Desligar", temp: "--" }), "Desligar")
    }

    function test_proximaMesmoDia() {
        compare(Logica.textoProxima([regra("Dom", "20:48")], domingo(20, 0)),
                "próxima: Dom 20:48 · Ligar 22°")
    }

    function test_proximaSemanaQueVem() {
        var p = Logica.proximaOcorrencia([regra("Dom", "20:48")], domingo(21, 0))
        compare(p.quando.getTime(), new Date(2026, 11, 13, 20, 48).getTime())
    }

    function test_mesmoMinutoVaiParaSemanaQueVem() {
        var p = Logica.proximaOcorrencia([regra("Dom", "20:48")], domingo(20, 48))
        compare(p.quando.getTime(), new Date(2026, 11, 13, 20, 48).getTime())
    }

    function test_escolheAMaisProxima() {
        var t = Logica.textoProxima([regra("Seg", "08:00"), regra("Dom", "20:48")], domingo(21, 0))
        verify(t.indexOf("próxima: Seg 08:00 · ") === 0, t)
    }

    function test_semRegras() {
        compare(Logica.textoProxima([], domingo(20, 0)), "sem automações")
    }

    function test_regraMalformadaIgnorada() {
        compare(Logica.textoProxima([regra("Xyz", "20:48"), regra("Dom", "99:99"), regra("Dom", "abc")],
                                    domingo(20, 0)), "sem automações")
    }

    function test_listarTodas_ordem() {
        var entrada = {
            CI103: [regra("Dom", "08:00"), regra("Seg", "09:00")],
            CI102: [regra("Seg", "09:00")]
        }
        var l = Logica.listarTodas(entrada, ["CI102", "CI103"])
        compare(l.length, 3)
        compare(l[0].sala, "CI102"); compare(l[0].dia, "Seg"); compare(l[0].hora, "09:00")
        compare(l[1].sala, "CI103"); compare(l[1].dia, "Seg")
        compare(l[2].sala, "CI103"); compare(l[2].dia, "Dom")
        compare(l[2].indice, 0)
        compare(l[1].indice, 1)
        compare(entrada.CI103[0].dia, "Dom")
    }

    function test_listarTodas_marcaForaDaLista() {
        var l = Logica.listarTodas({ ANTIGA: [regra("Seg", "08:00")] }, ["CI102"])
        compare(l[0].foraDaLista, true)
        l = Logica.listarTodas({ ANTIGA: [regra("Seg", "08:00")] }, undefined)
        compare(l[0].foraDaLista, true)
        l = Logica.listarTodas({ CI102: [regra("Seg", "08:00")] }, ["CI102"])
        compare(l[0].foraDaLista, false)
    }

    function test_msAteProximoMinuto() {
        // 20:48:15.000 -> faltam 45 s (+200 ms de folga)
        var t = new Date(2026, 11, 6, 20, 48, 15, 0).getTime()
        compare(Logica.msAteProximoMinuto(t) % 60000, 45200)
        // exatamente na virada: um minuto cheio (+folga)
        var v = new Date(2026, 11, 6, 20, 48, 0, 0).getTime()
        compare(Logica.msAteProximoMinuto(v) % 60000, 200)
        verify(Logica.msAteProximoMinuto(t + 44999) < 60201)
        verify(Logica.msAteProximoMinuto(t + 44999) >= 200)
    }

    function test_contadores() {
        compare(Logica.contarNaMalha(["CI102", "CI103", "AUD"], ["CI102", "CI103"]), 2)
        compare(Logica.contarLigadas(["Ligado", "Desligado", "Ligado"]), 2)
    }
}
