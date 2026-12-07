#include <QtTest>
#include <QTemporaryDir>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>

#include "savedata.h"

// O SaveData lê/grava no diretório atual: cada teste roda num diretório temporário.
class TstSaveData : public QObject
{
    Q_OBJECT

private slots:
    void todasRegrasVazioSemArquivo();
    void todasRegrasDevolveTodasAsSalas();
};

void TstSaveData::todasRegrasVazioSemArquivo()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir::setCurrent(dir.path());

    SaveData sd;
    // O construtor cria um agendamentos.json vazio: remove para cobrir o caminho "sem arquivo".
    QFile::remove(ARQUIVO_AGENDAMENTOS);
    QVERIFY(!QFile::exists(ARQUIVO_AGENDAMENTOS));

    const QJsonDocument doc = QJsonDocument::fromJson(sd.obter_todas_regras().toUtf8());
    QVERIFY(doc.isObject());
    QVERIFY(doc.object().isEmpty());
    QDir::setCurrent(QCoreApplication::applicationDirPath());
}

void TstSaveData::todasRegrasDevolveTodasAsSalas()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QDir::setCurrent(dir.path());

    SaveData sd;
    sd.adicionar_regra("CI102", "20:48", "Ligar", "22", "Dom");
    sd.adicionar_regra("CI103", "08:00", "Desligar", "--", "Seg");

    const QJsonObject obj = QJsonDocument::fromJson(sd.obter_todas_regras().toUtf8()).object();
    QVERIFY(obj.contains("CI102"));
    QVERIFY(obj.contains("CI103"));
    QCOMPARE(obj["CI102"].toArray().at(0).toObject()["hora"].toString(), QString("20:48"));
    QCOMPARE(obj["CI103"].toArray().at(0).toObject()["acao"].toString(), QString("Desligar"));
    QDir::setCurrent(QCoreApplication::applicationDirPath());
}

QTEST_GUILESS_MAIN(TstSaveData)
#include "tst_savedata.moc"
