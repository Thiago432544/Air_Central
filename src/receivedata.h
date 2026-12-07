#ifndef RECEIVEDATA_H
#define RECEIVEDATA_H

#include <QObject>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include <QDebug>
#include <QSerialPort>
#include <qserialportinfo.h>

#include "savedata.h"

class ReceiveData : public QObject
{
    Q_OBJECT

public:
    explicit ReceiveData(SaveData *saveData, QObject *parent = nullptr);

    // CORREÇÃO: Função restaurada para o main.cpp conseguir acessar a porta!
    QSerialPort* getSerialPort() { return serialPort; }

    Q_INVOKABLE bool conectar(QString nomePorta);

    Q_INVOKABLE QStringList list_ports();

public slots:
    // O próximo código lido pela ponte é salvo como "commandType" da "sala".
    void set_waited_command(QString sala, QString commandType);

signals:
    void newDeviceDetected(QString idEsp);
    void statusUpdated(QString idEsp, QString status, int temp);
    void timeRequested();
    // Mensagens novas do formato v1 (docs/REDE.md na branch rede/base-firmware)
    void ackReceived(QString de, int seq);
    void pongReceived(QString de, int seq);
    // Topologia ao vivo: resposta da ponte, linhas de log da malha e estado da porta.
    void topologiaRecebida(QJsonObject obj);
    void logDaMalha(QJsonObject obj);
    void conexaoMudou(bool aberta);

private slots:
    void read_data();
    void decode_data(QJsonObject obj);

private:
    QSerialPort *serialPort;
    QByteArray buffer;
    QString waitedCommand = "";
    QString waitedSala = "";

    SaveData *saveData;
};

#endif // RECEIVEDATA_H