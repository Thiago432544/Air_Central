pragma Singleton
import QtQuick
import QtCore

// Tema da UI nova: cores do modo claro (proposta "A") e escuro (proposta "B"),
// medidas e fonte. É o ÚNICO arquivo QML com cores literais: as telas e peças
// usam sempre Tema.<nome>. A escolha claro/escuro fica salva entre execuções.
QtObject {
    id: tema

    // ---- Claro / escuro (persistido no Settings, chave "temaEscuro") ----
    property alias escuro: preferencias.temaEscuro
    function alternar() { escuro = !escuro }

    readonly property Settings _preferencias: Settings {
        id: preferencias
        property bool temaEscuro: false   // abre no claro (melhor em projetor)
    }

    // ---- Cores ----
    readonly property color fundo:              escuro ? "#0b1220" : "#f4f6f8"
    readonly property color superficie:         escuro ? "#111a2e" : "#ffffff"
    readonly property color superficieAlt:      escuro ? "#1c2740" : "#f1f5f9"
    readonly property color borda:              escuro ? "#1e2a44" : "#e2e8f0"
    readonly property color bordaForte:         escuro ? "#334155" : "#cbd5e1"   // borda de peças sobre superficieAlt (nós da topologia)
    readonly property color texto:              escuro ? "#e2e8f0" : "#0f172a"
    // No claro, um pouco mais escuro que o #64748b da proposta A: lê melhor no projetor.
    readonly property color textoSuave:         escuro ? "#94a3b8" : "#475569"

    readonly property color destaque:           escuro ? "#22c55e" : "#16a34a"
    readonly property color destaqueSuave:      escuro ? "#14532d" : "#dcfce7"
    readonly property color destaqueForte:      escuro ? "#4ade80" : "#166534"   // texto sobre destaqueSuave
    readonly property color textoSobreDestaque: escuro ? "#0b1220" : "#ffffff"   // texto sobre destaque/perigo cheios

    readonly property color perigo:             escuro ? "#f87171" : "#dc2626"
    readonly property color perigoSuave:        escuro ? "#450a0a" : "#fee2e2"
    readonly property color perigoForte:        escuro ? "#fca5a5" : "#991b1b"   // texto sobre perigoSuave

    readonly property color aviso:              escuro ? "#fbbf24" : "#d97706"
    readonly property color info:               escuro ? "#22d3ee" : "#0891b2"
    readonly property color infoSuave:          escuro ? "#083344" : "#cffafe"
    readonly property color infoForte:          escuro ? "#67e8f9" : "#155e75"   // texto sobre infoSuave

    // Faixas do RSSI na topologia (linha pai → filho, bolinha no cartão e legenda).
    readonly property color sinalExcelente:     escuro ? "#22c55e" : "#15803d"
    readonly property color sinalBom:           escuro ? "#a3e635" : "#65a30d"
    readonly property color sinalFraco:         escuro ? "#f59e0b" : "#d97706"
    readonly property color sinalLimite:        escuro ? "#ef4444" : "#dc2626"
    readonly property color sinalSemMedida:     escuro ? "#64748b" : "#94a3b8"   // enlace conectado ainda sem RSSI (quando outros têm)

    readonly property color barraLateral:       escuro ? "#070c17" : "#0f172a"
    readonly property color barraLateralTexto:  escuro ? "#94a3b8" : "#cbd5e1"
    readonly property color barraLateralAtiva:  escuro ? "#111a2e" : "#1e293b"
    readonly property color barraLateralTextoAtivo: "#f8fafc"

    readonly property color transparente: "transparent"

    readonly property color sombra:             escuro ? "#59000000" : "#1f0f172a"

    // ---- Medidas ----
    readonly property int raioPequeno: 8      // botões, campos, itens do menu
    readonly property int raio: 12            // cartões
    readonly property int raioGrande: 16
    readonly property int espaco: 16
    readonly property int alturaControle: 36  // botões e seletores

    readonly property int fonteBase: 14
    readonly property int fontePequena: 12
    readonly property int fonteTitulo: 22
    readonly property int fonteGrande: 40
    readonly property string fonte: "Segoe UI"

    readonly property int duracaoTroca: 150   // animação de cor ao trocar de tema / hover

    // Cor de hover/pressionado a partir de uma cor base: escurece no claro e
    // clareia no escuro. nivel 1 = hover, 2 = pressionado.
    function realce(cor, nivel) {
        const fator = 1 + 0.08 * nivel
        return escuro ? Qt.lighter(cor, fator) : Qt.darker(cor, fator)
    }
}
