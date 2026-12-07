#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QIcon>
#include <QTimer>
#include <QDateTime>

#include "receivedata.h"
#include "senddata.h"
#include "savedata.h"
#include "estadomalha.h"

int main(int argc, char *argv[]) {
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
#endif
    QGuiApplication app(argc, argv);
    app.setWindowIcon(QIcon(":/qt/qml/Central_Ar_Condicionado/qml/icon.svg"));
    app.setOrganizationName("AirCentral");
    app.setApplicationName("Central");
    QQuickStyle::setStyle("Basic");

    // 1. Instanciamos apenas as classes que conversam com a Interface
    SaveData saveData;
    ReceiveData receiveData(&saveData);
    SendData sendData(receiveData.getSerialPort());

    // Um nó que reiniciou (sem RTC) pede a hora; a central responde na hora.
    QObject::connect(&receiveData, &ReceiveData::timeRequested,
                     &sendData, &SendData::send_time);

    // Entrega confiável (tarefa 2): o Ack de um nó confirma um envio pendente.
    QObject::connect(&receiveData, &ReceiveData::ackReceived,
                     &sendData, &SendData::on_ack);

    // Topologia ao vivo: a central pergunta à ponte e o EstadoMalha guarda o resultado.
    EstadoMalha estadoMalha;
    QSerialPort *porta = receiveData.getSerialPort();

    QObject::connect(&receiveData, &ReceiveData::topologiaRecebida, &estadoMalha,
                     [&estadoMalha](const QJsonObject &obj) {
        estadoMalha.receberTopologia(obj, QDateTime::currentMSecsSinceEpoch());
    });
    QObject::connect(&receiveData, &ReceiveData::logDaMalha, &sendData,
                     [&sendData](const QJsonObject &obj) {
        const QString tipo = obj["log"].toString();
        if (tipo == "nova_conexao" || tipo == "conexao_perdida" || tipo == "topologia_mudou")
            sendData.request_topologia();
    });
    QObject::connect(&receiveData, &ReceiveData::conexaoMudou, &sendData,
                     [&sendData, &estadoMalha, porta](bool aberta) {
        if (aberta) {
            sendData.request_topologia();
            if (porta->isOpen())
                sendData.requireEspsId();
        } else {
            estadoMalha.limpar();
        }
    });
    // Sala nova aprendida (nome chegou): confirma já a posição dela na malha,
    // para os cartões não piscarem como "desconectada" até a próxima consulta.
    QObject::connect(&receiveData, &ReceiveData::newDeviceDetected, &sendData,
                     [&sendData](const QString &) { sendData.request_topologia(); });
    QObject::connect(&estadoMalha, &EstadoMalha::precisaDeIds, &sendData,
                     [&sendData, porta]() {
        if (porta->isOpen())
            sendData.requireEspsId();
    });

    QTimer timerTopologia;
    timerTopologia.setInterval(3000);
    QObject::connect(&timerTopologia, &QTimer::timeout, &sendData, &SendData::request_topologia);
    timerTopologia.start();

    QTimer timerTick;
    timerTick.setInterval(1000);
    QObject::connect(&timerTick, &QTimer::timeout, &estadoMalha, [&estadoMalha, porta]() {
        const qint64 agora = QDateTime::currentMSecsSinceEpoch();
        estadoMalha.tick(agora);
        // Ponte muda (3 consultas sem resposta): some com a malha até a próxima resposta.
        if (porta->isOpen() && estadoMalha.temTopologia()
            && agora - estadoMalha.ultimaAtualizacaoMs() > 10000) {
            qDebug() << "Ponte sem resposta há 10 s: limpando a malha";
            estadoMalha.limpar();
        }
    });
    timerTick.start();

    QQmlApplicationEngine engine;

    // 2. Expondo as instâncias para o QML
    engine.rootContext()->setContextProperty("receiveData", &receiveData);
    engine.rootContext()->setContextProperty("sendData", &sendData);
    engine.rootContext()->setContextProperty("saveData", &saveData);
    engine.rootContext()->setContextProperty("estadoMalha", &estadoMalha);

    // Carrega o arquivo QML (Padrão Qt 6)
    engine.loadFromModule("Central_Ar_Condicionado", "Main");

    return app.exec();
}
