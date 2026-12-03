#ifndef ESTADOMALHA_H
#define ESTADOMALHA_H

#include <QObject>
#include <QJsonObject>
#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantList>

// Estado da malha painlessMesh visto pela central: árvore de nós, nomes das
// salas e quais salas estão conectadas. Só depende de QtCore (testável sem GUI).
class EstadoMalha : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QVariantList nos READ nos NOTIFY mudou)
    Q_PROPERTY(bool temTopologia READ temTopologia NOTIFY mudou)
    Q_PROPERTY(QStringList salasConectadas READ salasConectadas NOTIFY mudou)
    Q_PROPERTY(bool haNosSemNome READ haNosSemNome NOTIFY mudou)
    Q_PROPERTY(int totalConectados READ totalConectados NOTIFY mudou)
    Q_PROPERTY(qint64 ultimaAtualizacaoMs READ ultimaAtualizacaoMs NOTIFY mudou)

public:
    explicit EstadoMalha(QObject *parent = nullptr);

    QVariantList nos() const;
    bool temTopologia() const { return m_temTopologia; }
    QStringList salasConectadas() const;
    bool haNosSemNome() const;
    int totalConectados() const;
    qint64 ultimaAtualizacaoMs() const { return m_ultimaAtualizacaoMs; }

public slots:
    void receberTopologia(const QJsonObject &obj, qint64 agoraMs);
    void limpar();
    void tick(qint64 agoraMs);

signals:
    void mudou();
    void salaApareceu(QString nome);
    void precisaDeIds();

private:
    struct No {
        QString id;
        QString pai;   // "" na raiz
        int nivel = 0;
    };

    static constexpr qint64 kIntervaloPedidoIdsMs = 10000;

    QString nomeDe(const QString &id) const;

    // Nós da topologia atual, em pré-ordem (filhos por nodeId crescente).
    QList<No> m_nos;
    // Topologia anterior (conjunto de nós e pai de cada um) para a Task 3.
    QHash<QString, QString> m_paiAnterior;

    QHash<QString, QString> m_nomes; // nodeId -> nome da sala (sobrevive a limpar)
    bool m_temTopologia = false;
    qint64 m_ultimaAtualizacaoMs = 0;
    bool m_jaPediuIds = false;
    qint64 m_ultimoPedidoIdsMs = 0;
};

#endif // ESTADOMALHA_H
