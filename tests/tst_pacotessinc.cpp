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
            json(R"({"_padrao":{"Ligar":["1,2,3"],"24":["4,5"],"22":[]}})"),
            {});
        // Ligar a 24°: liga e, como a sala tem o código de 24, ajusta a temperatura.
        QCOMPARE(resumo(pacotes), QStringList({"Clear_Memory CI102",
                                               "Add_Code CI102 24",
                                               "Add_Code CI102 Ligar",
                                               "Add_Schedule CI102 Ligar",
                                               "Add_Schedule CI102 24"}));
        QCOMPARE(pacotes[3]["dia"].toInt(), 1);
        QCOMPARE(pacotes[3]["hora"].toString(), QString("08:00"));
        QCOMPARE(pacotes[4]["hora"].toString(), QString("08:00"));
    }

    // O bug: "Ligar a 22°" virava só o código "22"; sem /22.txt o nó não fazia nada.
    void ligarSemCodigoDaTemperaturaSoLiga()
    {
        const auto pacotes = montarPacotesSinc(
            json(R"({"CI102":[{"acao":"Ligar","temp":"22","dia":"Dom","hora":"20:48"}]})"),
            json(R"({"CI102":{"Ligar":["L"],"Desligar":["D"],"24":["T"]}})"),
            {});
        QCOMPARE(resumo(pacotes), QStringList({"Clear_Memory CI102",
                                               "Add_Code CI102 24",
                                               "Add_Code CI102 Desligar",
                                               "Add_Code CI102 Ligar",
                                               "Add_Schedule CI102 Ligar"}));
        QCOMPARE(pacotes[4]["dia"].toInt(), 0);
    }

    void desligarAgendaDesligar()
    {
        const auto pacotes = montarPacotesSinc(
            json(R"({"CI102":[{"acao":"Desligar","temp":"--","dia":"Sex","hora":"18:00"}]})"),
            json(R"({"CI102":{"Desligar":["D"]}})"),
            {});
        QCOMPARE(resumo(pacotes).last(), QString("Add_Schedule CI102 Desligar"));
    }

    void ultimoCodigoGravadoEhOEnviado()
    {
        const auto pacotes = montarPacotesSinc(json(R"({"A":[]})"),
                                               json(R"({"_padrao":{"Ligar":["velho","novo"]}})"), {});
        QCOMPARE(pacotes[1]["raw"].toString(), QString("novo"));
    }

    // O bug: sem agendamento nenhum, a sala nunca recebia os códigos.
    void salaSemAgendamentoTambemRecebeCodigos()
    {
        const auto pacotes = montarPacotesSinc(json("{}"),
                                               json(R"({"_padrao":{"Ligar":["1,2"],"Desligar":["3,4"]}})"),
                                               {"CI102"});
        QCOMPARE(resumo(pacotes), QStringList({"Clear_Memory CI102",
                                               "Add_Code CI102 Desligar",
                                               "Add_Code CI102 Ligar"}));
    }

    void salaNasDuasListasNaoRepete()
    {
        const auto pacotes = montarPacotesSinc(json(R"({"CI102":[]})"),
                                               json(R"({"_padrao":{"Ligar":["1"]}})"),
                                               {"CI102", "", "CI103"});
        QCOMPARE(resumo(pacotes), QStringList({"Clear_Memory CI102",
                                               "Add_Code CI102 Ligar",
                                               "Clear_Memory CI103",
                                               "Add_Code CI103 Ligar"}));
    }

    // Dois ares diferentes: cada nó recebe os códigos da própria sala.
    void cadaSalaRecebeOsSeusCodigos()
    {
        const auto pacotes = montarPacotesSinc(
            json("{}"),
            json(R"({"CI102":{"Ligar":["ar1"]},"CI103":{"Ligar":["ar2"]}})"),
            {"CI102", "CI103"});
        QCOMPARE(resumo(pacotes), QStringList({"Clear_Memory CI102",
                                               "Add_Code CI102 Ligar",
                                               "Clear_Memory CI103",
                                               "Add_Code CI103 Ligar"}));
        QCOMPARE(pacotes[1]["raw"].toString(), QString("ar1"));
        QCOMPARE(pacotes[3]["raw"].toString(), QString("ar2"));
    }
};

QTEST_GUILESS_MAIN(TstPacotesSinc)
#include "tst_pacotessinc.moc"
