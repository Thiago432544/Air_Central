#include "receivedata.h"

ReceiveData::ReceiveData(SaveData *saveData, QObject *parent) : QObject(parent) , saveData(saveData)
{
    serialPort = new QSerialPort(this);

    connect(serialPort, &QSerialPort::readyRead,
            this, &ReceiveData::read_data);

    // Fecha por qualquer motivo (botão ou cabo solto): avisa uma vez só.
    connect(serialPort, &QSerialPort::aboutToClose,
            this, [this]() { buffer.clear(); emit conexaoMudou(false); });
    connect(serialPort, &QSerialPort::errorOccurred, this,
            [this](QSerialPort::SerialPortError e) {
        if (e == QSerialPort::ResourceError && serialPort->isOpen()) {
            qDebug() << "Porta serial sumiu (cabo solto?):" << serialPort->errorString();
            serialPort->close();   // dispara aboutToClose
        }
    });
}

QStringList ReceiveData::list_ports() {
    QStringList nomesDasPortas;

    const auto portas = QSerialPortInfo::availablePorts();

    nomesDasPortas.append("--");
    for (const QSerialPortInfo &porta : portas) {
        nomesDasPortas.append(porta.portName());
    }
    return nomesDasPortas;
}

bool ReceiveData::conectar(QString nomePorta)
{
    if (serialPort == nullptr) {
        serialPort = new QSerialPort(this);
    }

    if (serialPort->isOpen()) {
        serialPort->close();
        qDebug() << "Desconectando da porta";
        return false;
    } else {
        serialPort->setPortName(nomePorta);

        serialPort->setBaudRate(QSerialPort::Baud115200);

        if (serialPort->open(QIODevice::ReadWrite)) {
            qDebug() << "Conectado com sucesso na porta:" << nomePorta;
            emit conexaoMudou(true);
            return true;
        } else {
            qDebug() << "Erro ao iniciar!" << serialPort->errorString();
            return false;
        }
    }
}

void ReceiveData::read_data()
{
    buffer.append(serialPort->readAll());

    while (buffer.contains('\n')) {
        int indexQuebra = buffer.indexOf('\n');

        QByteArray linha = buffer.left(indexQuebra).trimmed();

        buffer.remove(0, indexQuebra + 1);

        if (linha.isEmpty()) {
            continue;
        }

        QJsonParseError error;
        QJsonDocument doc = QJsonDocument::fromJson(linha, &error);

        if (doc.isNull() || error.error != QJsonParseError::NoError || !doc.isObject()) {
            qDebug() << "Dado recebido não é um JSON válido ou está corrompido:" << linha;
            continue;
        }

        QJsonObject jsonObject = doc.object();

        decode_data(jsonObject);
    }
}

void ReceiveData::decode_data(QJsonObject jsonObject)
{
    // Linhas de log da ponte e dos nós, ex.: {"log":"nova_conexao","t":...,"no":...}
    if (jsonObject.contains("log")) {
        qDebug() << "Log da malha:" << QJsonDocument(jsonObject).toJson(QJsonDocument::Compact);
        emit logDaMalha(jsonObject);
        return;
    }

    QString messageType = jsonObject["command"].toString();

    if (messageType == "Resposta_ID") {

        QString idEsp = jsonObject["id"].toString();
        qDebug() << "Novo ESP descoberto na rede Mesh:" << idEsp;

        emit newDeviceDetected(idEsp);
    }

    else if (messageType == "new_code") {
        if (waitedCommand.isEmpty()) {
            qDebug() << "Recebi um código IR, mas não estou em modo de cadastro. Ignorando.";
            return;
        }

        QString code = jsonObject["code"].toString();

        saveData->save_code(waitedSala, waitedCommand, code);

        waitedCommand = "";
        waitedSala = "";
        qDebug() << "Código salvo com sucesso!";
    }

    else if (messageType == "status_update") {

        QString idEsp = jsonObject["id"].toString();
        QString status = jsonObject["status"].toString();
        // O nó manda "temp" como número; toString() num número devolve "".
        int temp = jsonObject["temp"].toVariant().toInt();
        qDebug() << "Atualização:" << idEsp << status << temp;

        emit statusUpdated(idEsp, status, temp);
    }

    else if (messageType == "Need_Time") {
        qDebug() << "ESP sem hora válida pediu sincronização:" << jsonObject["id"].toString();
        emit timeRequested();
    }

    // --- Mensagens novas (rede) ---
    else if (messageType == "Ack") {
        QString de = jsonObject["de"].toString();
        int seq = jsonObject["seq"].toInt(-1);
        emit ackReceived(de, seq);
    }

    else if (messageType == "Pong") {
        QString de = jsonObject["de"].toString();
        int seq = jsonObject["seq"].toInt(-1);
        qDebug() << "Pong de" << de << "seq" << seq;
        emit pongReceived(de, seq);
    }

    else if (messageType == "Topologia") {
        // Sem qDebug: a central pergunta a cada 3 s e isso inundaria o terminal.
        emit topologiaRecebida(jsonObject);
    }
}

void ReceiveData::set_waited_command(QString sala, QString commandType)
{
    waitedSala = sala.isEmpty() ? CodigosIR::kPadrao : sala;
    waitedCommand = commandType;
    qDebug() << "ReceiveData agora está aguardando um código para:" << waitedSala << waitedCommand;
}