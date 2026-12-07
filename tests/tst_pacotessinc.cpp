#include <QtTest>
#include <QJsonArray>
#include <QJsonDocument>

#include "../src/pacotessinc.h"

static QJsonObject json(const char *texto)
{
    return QJsonDocument::fromJson(texto).object();
}

// Resumo de cada pacote: "comando id [name|code]".
static QStringList resumo(const QList<QJsonObject> &pacotes)
{
    QStringList r;
    for (const QJsonObject &p : pacotes) {
        QString s = p["command"].toString() + " " + p["id"].toString();
        if (p.contains("name")) s += " " + p["name"].toString();
        if (p.contains("code")) s += " " + p["code"].toString();
        r << s;
    }
    return r;
}

class TstPacotesSinc : public QObject
{
    Q_OBJECT
private slots:
    void salaComAgendamentoRecebeCodigosEHorarios()
    {
        const auto pacotes = montarPacotesSinc(
            json(R"({"CI102":[{"acao":"Ligar","temp":"24","dia":"Seg","hora":"08:00"}]})"),
            json(R"({"Ligar":["1,2,3"],"24":["4,5"],"22":[]})"),
            {});
        QCOMPARE(resumo(pacotes), QStringList({"Clear_Memory CI102",
                                               "Add_Code CI102 24",
                                               "Add_Code CI102 Ligar",
                                               "Add_Schedule CI102 24"}));
        QCOMPARE(pacotes[3]["dia"].toInt(), 1);
        QCOMPARE(pacotes[3]["hora"].toString(), QString("08:00"));
    }

    void ultimoCodigoGravadoEhOEnviado()
    {
        const auto pacotes = montarPacotesSinc(json(R"({"A":[]})"),
                                               json(R"({"Ligar":["velho","novo"]})"), {});
        QCOMPARE(pacotes[1]["raw"].toString(), QString("novo"));
    }

    // O bug: sem agendamento nenhum, a sala nunca recebia os códigos.
    void salaSemAgendamentoTambemRecebeCodigos()
    {
        const auto pacotes = montarPacotesSinc(json("{}"),
                                               json(R"({"Ligar":["1,2"],"Desligar":["3,4"]})"),
                                               {"CI102"});
        QCOMPARE(resumo(pacotes), QStringList({"Clear_Memory CI102",
                                               "Add_Code CI102 Desligar",
                                               "Add_Code CI102 Ligar"}));
    }

    void salaNasDuasListasNaoRepete()
    {
        const auto pacotes = montarPacotesSinc(json(R"({"CI102":[]})"),
                                               json(R"({"Ligar":["1"]})"),
                                               {"CI102", "", "CI103"});
        QCOMPARE(resumo(pacotes), QStringList({"Clear_Memory CI102",
                                               "Add_Code CI102 Ligar",
                                               "Clear_Memory CI103",
                                               "Add_Code CI103 Ligar"}));
    }
};

QTEST_GUILESS_MAIN(TstPacotesSinc)
#include "tst_pacotessinc.moc"
