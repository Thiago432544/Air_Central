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
    Q_PROPERTY(QVariantList historico READ historico NOTIFY mudou)

public:
    explicit EstadoMalha(QObject *parent = nullptr);

    QVariantList nos() const;
    bool temTopologia() const { return m_temTopologia; }
    QStringList salasConectadas() const;
    bool haNosSemNome() const;
    int totalConectados() const;
    qint64 ultimaAtualizacaoMs() const { return m_ultimaAtualizacaoMs; }
    QVariantList historico() const { return m_historico; }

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

    // Nó que caiu: fica como fantasma por kFantasmaMs e é lembrado por kLembrancaMs.
    struct Queda {
        QString id;
        QString paiAntigo;
        int nivelAntigo = 0;
        qint64 quedaMs = 0;
        bool pendurado = false; // o pai antigo também sumiu na mesma comparação
    };

    static constexpr qint64 kIntervaloPedidoIdsMs = 10000;
    static constexpr qint64 kFantasmaMs = 5000;
    static constexpr qint64 kLembrancaMs = 300000;
    static constexpr int kMaxHistorico = 20;

    void registrar(qint64 agoraMs, const QString &texto, const QString &tipo);

    QString nomeDe(const QString &id) const;

    // Nós da topologia atual, em pré-ordem (filhos por nodeId crescente).
    QList<No> m_nos;
    // Quedas ainda exibidas como fantasma (ordem de queda; pais antes dos filhos).
    QList<Queda> m_fantasmas;
    // Quedas lembradas (inclui fantasmas já expirados) para medir o retorno.
    QHash<QString, Queda> m_quedas;
    QVariantList m_historico; // mais novo primeiro
    qint64 m_seq = 0;         // contador crescente dos itens do histórico

    QHash<QString, QString> m_nomes; // nodeId -> nome da sala (sobrevive a limpar)
    // nodeId -> RSSI (dBm, -100..-1) do enlace do nó com o pai, do mapa "rssi"
    // da última Topologia (trocado inteiro a cada uma; vazio em ponte antiga).
    QHash<QString, int> m_rssi;
    // nodeId -> SNR (dB, arredondado) do mesmo enlace, do mapa "snr" (só ESP32 manda).
    QHash<QString, int> m_snr;
    bool m_temTopologia = false;
    qint64 m_ultimaAtualizacaoMs = 0;
    bool m_jaPediuIds = false;
    qint64 m_ultimoPedidoIdsMs = 0;
};

#endif // ESTADOMALHA_H
