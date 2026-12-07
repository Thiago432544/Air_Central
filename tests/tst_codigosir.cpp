#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>

#include "../src/codigosir.h"

using namespace CodigosIR;

static QJsonObject json(const char *texto)
{
    return QJsonDocument::fromJson(texto).object();
}

class TstCodigosIR : public QObject
{
    Q_OBJECT
private slots:
    void formatoAntigoViraPadrao()
    {
        const QJsonObject novo = migrar(json(R"({"Ligar":["a"],"Desligar":[],"24":["t"]})"));
        QCOMPARE(novo.keys(), QStringList({kPadrao}));
        QCOMPARE(novo[kPadrao].toObject()["Ligar"].toArray().last().toString(), QString("a"));
        QCOMPARE(novo[kPadrao].toObject()["24"].toArray().last().toString(), QString("t"));
    }

    void formatoNovoFicaIgual()
    {
        const QJsonObject dados = json(R"({"_padrao":{"Ligar":["a"]},"CI102":{"Ligar":["b"]}})");
        QCOMPARE(migrar(dados), dados);
    }

    void vazioFicaVazio()
    {
        QCOMPARE(migrar(QJsonObject()), QJsonObject());
    }

    void adicionarEContarPorSala()
    {
        QJsonObject d;
        d = adicionar(d, "CI102", "Ligar", "a");
        d = adicionar(d, "CI102", "Ligar", "b");
        d = adicionar(d, "CI102", "Ligar", "b"); // repetido: ignora
        d = adicionar(d, "CI103", "Ligar", "c");
        QCOMPARE(contar(d, "CI102", "Ligar"), 2);
        QCOMPARE(contar(d, "CI103", "Ligar"), 1);
        QCOMPARE(contar(d, "CI103", "Desligar"), 0);
        QCOMPARE(contar(d, "CI999", "Ligar"), 0);
    }

    void apagarUltimoSoDaquelaSala()
    {
        QJsonObject d = json(R"({"CI102":{"Ligar":["a","b"]},"CI103":{"Ligar":["c"]}})");
        d = apagarUltimo(d, "CI102", "Ligar");
        QCOMPARE(contar(d, "CI102", "Ligar"), 1);
        QCOMPARE(d["CI102"].toObject()["Ligar"].toArray().last().toString(), QString("a"));
        QCOMPARE(contar(d, "CI103", "Ligar"), 1);
        d = apagarUltimo(d, "CI104", "Ligar"); // sala sem códigos: nada muda
        QCOMPARE(contar(d, "CI103", "Ligar"), 1);
    }

    void apagarSalaNaoMexeNasOutras()
    {
        QJsonObject d = json(R"({"_padrao":{"Ligar":["p"]},"CI102":{"Ligar":["a"]},"CI103":{"Ligar":["c"]}})");
        d = apagarSala(d, "CI102");
        QCOMPARE(contar(d, "CI102", "Ligar"), 0);
        QCOMPARE(contar(d, "CI103", "Ligar"), 1);
        QCOMPARE(contar(d, kPadrao, "Ligar"), 1);
    }

    void salaUsaOsSeusEOPadraoNoQueFalta()
    {
        const QJsonObject d = json(R"({
            "_padrao": {"Ligar":["pL"],"Desligar":["pD"],"24":[]},
            "CI102":   {"Ligar":["a1","a2"],"Desligar":[]},
            "CI103":   {"24":["t"]}
        })");

        const QJsonObject ci102 = codigosDaSala(d, "CI102");
        QCOMPARE(ci102["Ligar"].toArray().last().toString(), QString("a2"));
        QCOMPARE(ci102["Desligar"].toArray().last().toString(), QString("pD")); // lista vazia: usa o padrão
        QVERIFY(!ci102.contains("24"));                                          // ninguém tem: fica de fora

        const QJsonObject ci103 = codigosDaSala(d, "CI103");
        QCOMPARE(ci103["Ligar"].toArray().last().toString(), QString("pL"));
        QCOMPARE(ci103["24"].toArray().last().toString(), QString("t"));

        const QJsonObject outra = codigosDaSala(d, "CI999");
        QCOMPARE(outra.keys(), QStringList({"Desligar", "Ligar"}));
    }
};

QTEST_GUILESS_MAIN(TstCodigosIR)
#include "tst_codigosir.moc"
