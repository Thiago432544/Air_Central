#include "estadomalha.h"

#include <QDateTime>
#include <QSet>
#include <QJsonArray>
#include <QVariantMap>
#include <algorithm>

namespace {

struct Filho {
    quint64 id;
    QJsonObject obj;
};

// Percorre a árvore em pré-ordem, filhos ordenados por nodeId numérico.
template <typename Fn>
void percorrer(const QJsonObject &no, const QString &pai, int nivel, QSet<quint64> &vistos, Fn &&visita)
{
    const quint64 idNum = no.value("nodeId").toVariant().toULongLong();
    if (idNum == 0)
        return; // nodeId ausente ou não numérico: ignora o nó e sua subárvore
    if (vistos.contains(idNum))
        return; // nodeId repetido (malha reorganizando): fica a primeira ocorrência
    vistos.insert(idNum);
    const QString id = QString::number(idNum);
    visita(id, pai, nivel);

    QList<Filho> filhos;
    const QJsonArray subs = no.value("subs").toArray();
    for (const QJsonValue &v : subs) {
        const QJsonObject o = v.toObject();
        filhos.append({o.value("nodeId").toVariant().toULongLong(), o});
    }
    std::sort(filhos.begin(), filhos.end(),
              [](const Filho &a, const Filho &b) { return a.id < b.id; });
    for (const Filho &f : filhos)
        percorrer(f.obj, id, nivel + 1, vistos, visita);
}

// Mapa {"<nodeId decimal>": número} da Topologia ("rssi", "snr") -> nodeId ->
// valor arredondado. Ignora chave que não é nodeId, valor que não é número e
// valor (já arredondado) fora de mínimo..máximo. Sem o mapa: vazio.
QHash<QString, int> lerMapaPorNo(const QJsonValue &mapa, int minimo, int maximo)
{
    QHash<QString, int> r;
    const QJsonObject o = mapa.toObject();
    for (auto it = o.begin(); it != o.end(); ++it) {
        const quint64 idNum = it.key().toULongLong();
        if (idNum == 0 || !it.value().isDouble())
            continue;
        const double v = it.value().toDouble();
        if (v < minimo - 1.0 || v > maximo + 1.0)
            continue; // longe da faixa (e não estoura o qRound)
        const int arredondado = qRound(v);
        if (arredondado < minimo || arredondado > maximo)
            continue;
        r.insert(QString::number(idNum), arredondado);
    }
    return r;
}

} // namespace

EstadoMalha::EstadoMalha(QObject *parent) : QObject(parent) {}

QString EstadoMalha::nomeDe(const QString &id) const
{
    return m_nomes.value(id);
}

void EstadoMalha::registrar(qint64 agoraMs, const QString &texto, const QString &tipo)
{
    QVariantMap item;
    item["hora"] = QDateTime::fromMSecsSinceEpoch(agoraMs).toString("HH:mm:ss");
    item["texto"] = texto;
    item["tipo"] = tipo;
    item["seq"] = ++m_seq;
    m_historico.prepend(item);
    while (m_historico.size() > kMaxHistorico)
        m_historico.removeLast();
}

QVariantList EstadoMalha::nos() const
{
    struct Item {
        No no;
        bool conectado;
    };
    QList<Item> itens;
    for (const No &n : m_nos)
        itens.append({n, true});

    // Cada fantasma entra logo depois da subárvore do pai antigo (que pode ser
    // outro fantasma já inserido); sem o pai na lista, vai para o fim.
    for (const Queda &q : m_fantasmas) {
        int pos = int(itens.size());
        for (int p = 0; p < itens.size(); ++p) {
            if (itens.at(p).no.id == q.paiAntigo) {
                pos = p + 1;
                while (pos < itens.size() && itens.at(pos).no.nivel > itens.at(p).no.nivel)
                    ++pos;
                break;
            }
        }
        itens.insert(pos, {No{q.id, q.paiAntigo, q.nivelAntigo}, false});
    }

    QVariantList lista;
    for (int i = 0; i < itens.size(); ++i) {
        const No &n = itens.at(i).no;
        const bool ponte = (i == 0 && itens.at(i).conectado);
        QString nome = ponte ? QStringLiteral("Ponte") : nomeDe(n.id);
        if (nome.isEmpty())
            nome = n.id;
        QVariantMap m;
        m["nodeId"] = n.id;
        m["nome"] = nome;
        m["pai"] = n.pai;
        m["nivel"] = n.nivel;
        m["conectado"] = itens.at(i).conectado;
        m["ponte"] = ponte;
        // RSSI do enlace com o pai: só para nó conectado que não é a ponte.
        // Sem valor: temRssi falso e rssi 0 (RSSI válido vai de -100 a -1).
        const auto r = m_rssi.constFind(n.id);
        const bool temRssi = itens.at(i).conectado && !ponte && r != m_rssi.constEnd();
        m["temRssi"] = temRssi;
        m["rssi"] = temRssi ? *r : 0;
        // SNR do mesmo enlace (só ESP32 manda), com as mesmas regras.
        const auto s = m_snr.constFind(n.id);
        const bool temSnr = itens.at(i).conectado && !ponte && s != m_snr.constEnd();
        m["temSnr"] = temSnr;
        m["snr"] = temSnr ? *s : 0;
        lista.append(m);
    }
    return lista;
}

QStringList EstadoMalha::salasConectadas() const
{
    QStringList r;
    for (int i = 1; i < m_nos.size(); ++i) {
        const QString nome = nomeDe(m_nos.at(i).id);
        if (!nome.isEmpty())
            r << nome;
    }
    return r;
}

bool EstadoMalha::haNosSemNome() const
{
    for (int i = 1; i < m_nos.size(); ++i)
        if (nomeDe(m_nos.at(i).id).isEmpty())
            return true;
    return false;
}

int EstadoMalha::totalConectados() const
{
    return qMax(0, int(m_nos.size()) - 1);
}

void EstadoMalha::receberTopologia(const QJsonObject &obj, qint64 agoraMs)
{
    const QJsonValue arv = obj.value("arvore");
    if (!arv.isObject())
        return;

    QList<No> novos;
    QSet<quint64> vistos;
    percorrer(arv.toObject(), QString(), 0, vistos,
              [&novos](const QString &id, const QString &pai, int nivel) {
                  novos.append({id, pai, nivel});
              });
    if (novos.isEmpty())
        return; // raiz sem nodeId válido

    // Guarda o estado anterior (nome com que cada nó estava conectado).
    QSet<QString> nomesAntes;
    for (int i = 1; i < m_nos.size(); ++i) {
        const No &n = m_nos.at(i);
        if (!nomeDe(n.id).isEmpty())
            nomesAntes.insert(n.id + QLatin1Char('|') + nomeDe(n.id));
    }
    const bool tinhaTopologia = m_temTopologia;
    const QList<No> antigos = m_nos;

    // Nomes novos (podem faltar em firmware antigo da ponte).
    const QJsonObject nomes = obj.value("nomes").toObject();
    for (auto it = nomes.begin(); it != nomes.end(); ++it) {
        const QString nome = it.value().toString();
        if (!nome.isEmpty())
            m_nomes.insert(it.key(), nome);
    }

    // RSSI (dBm) e SNR (dB, só ESP32) de cada enlace (formato v1.1; ponte
    // antiga não manda: fica tudo sem valor). Trocados inteiros a cada Topologia.
    m_rssi = lerMapaPorNo(obj.value("rssi"), -100, -1);
    m_snr = lerMapaPorNo(obj.value("snr"), -50, 100);

    m_nos = novos;
    m_temTopologia = true;
    m_ultimaAtualizacaoMs = agoraMs;

    if (tinhaTopologia) {
        const QString raizAntiga = antigos.first().id;
        const QString raizNova = novos.first().id;
        auto nomeTexto = [this](const QString &id, const QString &raiz) {
            if (id == raiz)
                return QStringLiteral("Ponte");
            const QString n = nomeDe(id);
            return n.isEmpty() ? id : n;
        };
        auto segundos = [](qint64 ms) {
            return QString::number(ms / 1000.0, 'f', 1).replace('.', ',');
        };

        QSet<QString> idsAntes, idsAgora;
        for (int i = 1; i < antigos.size(); ++i) idsAntes.insert(antigos.at(i).id);
        for (int i = 1; i < novos.size(); ++i) idsAgora.insert(novos.at(i).id);

        // Sumiram (pré-ordem anterior: pais antes dos filhos).
        for (int i = 1; i < antigos.size(); ++i) {
            const No &n = antigos.at(i);
            if (idsAgora.contains(n.id))
                continue;
            Queda q;
            q.id = n.id;
            q.paiAntigo = n.pai;
            q.nivelAntigo = n.nivel;
            q.quedaMs = agoraMs;
            q.pendurado = idsAntes.contains(n.pai) && !idsAgora.contains(n.pai);
            m_quedas.insert(q.id, q);
            m_fantasmas.append(q);
            if (q.pendurado)
                registrar(agoraMs, QStringLiteral("%1 caiu junto (estava ligada em %2)")
                                       .arg(nomeTexto(q.id, raizAntiga), nomeTexto(q.paiAntigo, raizAntiga)),
                          QStringLiteral("caiu"));
            else
                registrar(agoraMs, QStringLiteral("%1 desconectou").arg(nomeTexto(q.id, raizAntiga)),
                          QStringLiteral("caiu"));
        }

        // Apareceram (pré-ordem nova).
        for (int i = 1; i < novos.size(); ++i) {
            const No &n = novos.at(i);
            if (idsAntes.contains(n.id))
                continue;
            const QString nome = nomeTexto(n.id, raizNova);
            const auto it = m_quedas.constFind(n.id);
            if (it != m_quedas.constEnd() && agoraMs - it->quedaMs < kLembrancaMs) {
                const Queda q = *it;
                const QString s = segundos(agoraMs - q.quedaMs);
                if (!q.pendurado)
                    registrar(agoraMs, QStringLiteral("%1 voltou após %2 s fora").arg(nome, s),
                              QStringLiteral("voltou"));
                else if (n.pai != q.paiAntigo)
                    registrar(agoraMs, QStringLiteral("%1 reconectada por outro caminho em %2 s (via %3)")
                                           .arg(nome, s, nomeTexto(n.pai, raizNova)),
                              QStringLiteral("voltou"));
                else
                    registrar(agoraMs, QStringLiteral("%1 reconectada em %2 s (via %3)")
                                           .arg(nome, s, nomeTexto(n.pai, raizNova)),
                              QStringLiteral("voltou"));
            } else {
                registrar(agoraMs, QStringLiteral("%1 conectou").arg(nome), QStringLiteral("conectou"));
            }
            m_quedas.remove(n.id);
        }
        // Fantasmas de quem voltou saem já.
        for (int i = int(m_fantasmas.size()) - 1; i >= 0; --i)
            if (idsAgora.contains(m_fantasmas.at(i).id))
                m_fantasmas.removeAt(i);
    }

    QStringList apareceram;
    bool semNome = false;
    for (int i = 1; i < m_nos.size(); ++i) {
        const QString &id = m_nos.at(i).id;
        const QString nome = nomeDe(id);
        if (nome.isEmpty())
            semNome = true;
        else if (!nomesAntes.contains(id + QLatin1Char('|') + nome))
            apareceram << nome;
    }

    emit mudou();
    for (const QString &nome : apareceram)
        emit salaApareceu(nome);

    if (semNome && (!m_jaPediuIds || agoraMs - m_ultimoPedidoIdsMs >= kIntervaloPedidoIdsMs)) {
        m_jaPediuIds = true;
        m_ultimoPedidoIdsMs = agoraMs;
        emit precisaDeIds();
    }
}

void EstadoMalha::limpar()
{
    m_nos.clear();
    m_fantasmas.clear();
    m_quedas.clear();
    m_rssi.clear();
    m_snr.clear();
    m_temTopologia = false;
    emit mudou();
}

void EstadoMalha::tick(qint64 agoraMs)
{
    bool mudouAlgo = false;
    for (int i = int(m_fantasmas.size()) - 1; i >= 0; --i) {
        if (agoraMs - m_fantasmas.at(i).quedaMs >= kFantasmaMs) {
            m_fantasmas.removeAt(i);
            mudouAlgo = true;
        }
    }
    // Esquece quedas antigas (não afeta o que é exibido).
    for (auto it = m_quedas.begin(); it != m_quedas.end();) {
        if (agoraMs - it->quedaMs >= kLembrancaMs)
            it = m_quedas.erase(it);
        else
            ++it;
    }
    if (mudouAlgo)
        emit mudou();
}
