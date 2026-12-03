#include "estadomalha.h"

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
void percorrer(const QJsonObject &no, const QString &pai, int nivel, Fn &&visita)
{
    const QString id = QString::number(no.value("nodeId").toVariant().toULongLong());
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
        percorrer(f.obj, id, nivel + 1, visita);
}

} // namespace

EstadoMalha::EstadoMalha(QObject *parent) : QObject(parent) {}

QString EstadoMalha::nomeDe(const QString &id) const
{
    return m_nomes.value(id);
}

QVariantList EstadoMalha::nos() const
{
    QVariantList lista;
    for (int i = 0; i < m_nos.size(); ++i) {
        const No &n = m_nos.at(i);
        const bool ponte = (i == 0);
        QString nome = ponte ? QStringLiteral("Ponte") : nomeDe(n.id);
        if (nome.isEmpty())
            nome = n.id;
        QVariantMap m;
        m["nodeId"] = n.id;
        m["nome"] = nome;
        m["pai"] = n.pai;
        m["nivel"] = n.nivel;
        m["conectado"] = true;
        m["ponte"] = ponte;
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

    // Guarda o estado anterior (nome com que cada nó estava conectado).
    QHash<QString, QString> paiAntes;
    QSet<QString> nomesAntes;
    for (int i = 0; i < m_nos.size(); ++i) {
        const No &n = m_nos.at(i);
        paiAntes.insert(n.id, n.pai);
        if (i > 0 && !nomeDe(n.id).isEmpty())
            nomesAntes.insert(n.id + QLatin1Char('|') + nomeDe(n.id));
    }
    const bool tinhaTopologia = m_temTopologia;

    // Nomes novos (podem faltar em firmware antigo da ponte).
    const QJsonObject nomes = obj.value("nomes").toObject();
    for (auto it = nomes.begin(); it != nomes.end(); ++it) {
        const QString nome = it.value().toString();
        if (!nome.isEmpty())
            m_nomes.insert(it.key(), nome);
    }

    QList<No> novos;
    percorrer(arv.toObject(), QString(), 0,
              [&novos](const QString &id, const QString &pai, int nivel) {
                  novos.append({id, pai, nivel});
              });

    m_nos = novos;
    m_paiAnterior = tinhaTopologia ? paiAntes : QHash<QString, QString>();
    m_temTopologia = true;
    m_ultimaAtualizacaoMs = agoraMs;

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
    m_paiAnterior.clear();
    m_temTopologia = false;
    emit mudou();
}

void EstadoMalha::tick(qint64 agoraMs)
{
    Q_UNUSED(agoraMs);
    // Reservado para a Task 3 (fantasmas e histórico).
}
