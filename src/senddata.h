#ifndef SENDDATA_H
#define SENDDATA_H

#include <QObject>
#include <QSerialPort>
#include <QSerialPortInfo>
#include <QJsonObject>
#include <QJsonDocument>
#include <QQueue>
#include <QDebug>
#include <QJsonArray>
#include <QFile>
#include <QTimer>
#include <QDate>
#include <QHash>
#include <QPair>
#include <QList>
#include <QElapsedTimer>
#include <QDateTime>

class SendData : public QObject
{
    Q_OBJECT
public:
    explicit SendData(QSerialPort *portaSerial, QObject *parent = nullptr);

    void send_data(QJsonObject jsonCommand);

    // Envio com confirmação (tarefa 2): numera a mensagem com "seq" e a envia.
    void send_reliable(QJsonObject jsonCommand);

    // salas: as salas da lista; recebem os códigos IR mesmo sem agendamento.
    Q_INVOKABLE void sinc_esp_data(const QStringList &salas);
    Q_INVOKABLE void send_time();
    Q_INVOKABLE void send_command_status(QString idEsp, QString status);
    Q_INVOKABLE void send_command_temp(QString idEsp, QString temperatura);
    Q_INVOKABLE void requireEspsId();
    // Pede a topologia da malha à ponte. Não faz nada com a porta fechada
    // (sem popup) e não usa a fila de sync nem os pendentes.
    Q_INVOKABLE void request_topologia();
    Q_INVOKABLE void require_ir_read();
    Q_INVOKABLE void require_espID_change(const QString idEsp, const QString newId);

public slots:
    // Chamado quando chega {"command":"Ack","de":...,"seq":...} de um nó.
    void on_ack(QString de, int seq);

signals:
    void errorOccurred(QString errorMessage);
    // Emitido quando uma mensagem confiável esgota as tentativas sem Ack.
    void deliveryFailed(QString idEsp, QString command);
    // Emitido quando o Ack chega; rttMs conta desde o primeiro envio.
    void deliveryConfirmed(QString idEsp, QString command, int rttMs);
    void syncStarted(int totalPacotes);
    void syncProgress(int pacotesRestantes);
    void syncFinished();

private slots:
    void process_data();
    void checar_pendentes();

private:
    QSerialPort *serial;

    QJsonObject build_time_command() const;

    QTimer *timerFila;
    qint64 ultimoEnvioHora = 0;
    QQueue<QJsonObject> filaDeMensagens;

    // Entrega confiável (tarefa 2): stop-and-wait por comando
    struct Pendente {
        QJsonObject mensagem;   // a MESMA mensagem (mesmo seq) é reenviada
        QString id;             // sala de destino
        QString rotulo;         // texto para o usuário (ex.: "Ligar", "22")
        int tentativas;         // quantas vezes já foi enviada
        qint64 enviadoEm;       // ms (relógio monotônico) do primeiro envio
        qint64 prazo;           // ms em que o timeout da tentativa atual vence
        qint64 ultimoEnvio;     // ms do envio da tentativa atual (para o RTT dela)
    };
    static constexpr int kMaxTentativas = 3;      // envio original + reenvios
    static constexpr int kPrazoMs       = 2000;   // espera por Ack a cada tentativa
    static constexpr int kTickMs        = 250;    // frequência de checagem

    // Começa nos segundos do relógio, e não em 1: assim o seq não se repete entre
    // uma abertura e outra da central (o nó descartaria como duplicata o 1º
    // comando depois de reabrir). Cabe num int até 2038.
    int proximoSeq = int(QDateTime::currentSecsSinceEpoch());
    QHash<int, Pendente> pendentes; // seq -> mensagem ainda sem Ack
    QTimer *timerReenvio;
    QElapsedTimer relogio;
};

#endif // SENDDATA_H