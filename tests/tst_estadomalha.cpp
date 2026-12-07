#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QRegularExpression>

#include "../src/estadomalha.h"

static QJsonObject topo(const QString &json)
{
    return QJsonDocument::fromJson(json.toUtf8()).object();
}

static const char *kArvore =
    R"({"arvore":{"nodeId":1,"subs":[{"nodeId":30,"subs":[{"nodeId":40}]},{"nodeId":20}]},)"
    R"("nomes":{"20":"A","30":"B","40":"C"}})";

class TstEstadoMalha : public QObject
{
    Q_OBJECT

private:
    static QStringList campo(EstadoMalha &m, const QString &chave)
    {
        QStringList r;
        for (const QVariant &v : m.nos())
            r << v.toMap().value(chave).toString();
        return r;
    }

private slots:
    void arvoreViraListaEmPreOrdem()
    {
        EstadoMalha m;
        m.receberTopologia(topo(kArvore), 0);
        const QVariantList nos = m.nos();
        QCOMPARE(nos.size(), 4);
        QCOMPARE(campo(m, "nodeId"), (QStringList{"1", "20", "30", "40"}));
        QCOMPARE(campo(m, "pai"), (QStringList{"", "1", "1", "30"}));
        QCOMPARE(campo(m, "nome"), (QStringList{"Ponte", "A", "B", "C"}));
        QList<int> niveis;
        for (const QVariant &v : nos) niveis << v.toMap().value("nivel").toInt();
        QCOMPARE(niveis, (QList<int>{0, 1, 1, 2}));
        for (int i = 0; i < nos.size(); ++i) {
            QCOMPARE(nos[i].toMap().value("ponte").toBool(), i == 0);
            QVERIFY(nos[i].toMap().value("conectado").toBool());
        }
    }

    void totalESalasConectadas()
    {
        EstadoMalha m;
        m.receberTopologia(topo(kArvore), 0);
        QCOMPARE(m.totalConectados(), 3);
        QVERIFY(m.salasConectadas().contains("A"));
        QVERIFY(m.salasConectadas().contains("B"));
        QVERIFY(m.salasConectadas().contains("C"));
        QVERIFY(m.temTopologia());
        QVERIFY(!m.haNosSemNome());
    }

    void topologiaSemNomesUsaNumero()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":440463933}]}})"), 0);
        QCOMPARE(m.nos().at(1).toMap().value("nome").toString(), QString("440463933"));
        QVERIFY(m.haNosSemNome());
        QVERIFY(m.salasConectadas().isEmpty());
    }

    void salasForaFicamSemInfoComNoSemNome()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":30}]},"nomes":{"20":"A"}})"), 0);
        QVERIFY(m.haNosSemNome());
        QCOMPARE(m.salasConectadas(), QStringList{"A"});
    }

    void nomesSaoLembrados()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]}})"), 1000);
        QCOMPARE(m.nos().at(1).toMap().value("nome").toString(), QString("A"));
    }

    void renomearTrocaNomeConectado()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"Z"}})"), 1000);
        QCOMPARE(m.salasConectadas(), QStringList{"Z"});
    }

    void nodeIdGrandeNaoEstoura()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":3054896521}]}})"), 0);
        QCOMPARE(m.nos().at(1).toMap().value("nodeId").toString(), QString("3054896521"));
    }

    void topologiaSemArvoreIgnorada()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"nos":0})"), 0);
        QVERIFY(!m.temTopologia());
        m.receberTopologia(topo(kArvore), 100);
        m.receberTopologia(topo(R"({"nos":0})"), 200);
        QVERIFY(m.temTopologia());
        QCOMPARE(m.nos().size(), 4);
        QCOMPARE(m.ultimaAtualizacaoMs(), qint64(100));
    }

    void limparVoltaParaSemInfo()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.limpar();
        QVERIFY(!m.temTopologia());
        QVERIFY(m.nos().isEmpty());
        QVERIFY(m.salasConectadas().isEmpty());
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]}})"), 5000);
        QCOMPARE(m.nos().at(1).toMap().value("nome").toString(), QString("A"));
    }

    void salaApareceuUmaVez()
    {
        EstadoMalha m;
        QSignalSpy spy(&m, &EstadoMalha::salaApareceu);
        const QString j = R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})";
        m.receberTopologia(topo(j), 0);
        m.receberTopologia(topo(j), 1000);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(spy.at(0).at(0).toString(), QString("A"));
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"Z"}})"), 2000);
        QCOMPARE(spy.count(), 2);
        QCOMPARE(spy.at(1).at(0).toString(), QString("Z"));
    }

    void precisaDeIdsComLimite()
    {
        EstadoMalha m;
        QSignalSpy spy(&m, &EstadoMalha::precisaDeIds);
        const QJsonObject semNome = topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]}})");
        m.receberTopologia(semNome, 0);
        QCOMPARE(spy.count(), 1);
        m.receberTopologia(semNome, 5000);
        QCOMPARE(spy.count(), 1);
        m.receberTopologia(semNome, 10000);
        QCOMPARE(spy.count(), 2);

        EstadoMalha n;
        QSignalSpy spy2(&n, &EstadoMalha::precisaDeIds);
        n.receberTopologia(topo(kArvore), 0);
        QCOMPARE(spy2.count(), 0);
    }

    // ---- Task 3: quedas, fantasmas e histórico ----

private:
    static QStringList textos(EstadoMalha &m)
    {
        QStringList r;
        for (const QVariant &v : m.historico())
            r << v.toMap().value("texto").toString();
        return r;
    }
    static QVariantMap achaNo(EstadoMalha &m, const QString &id)
    {
        for (const QVariant &v : m.nos())
            if (v.toMap().value("nodeId").toString() == id)
                return v.toMap();
        return QVariantMap();
    }

private slots:
    void quedaDiretaEVolta()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1}})"), 1000);
        QCOMPARE(m.historico().at(0).toMap().value("texto").toString(), QString("A desconectou"));
        QCOMPARE(m.historico().at(0).toMap().value("tipo").toString(), QString("caiu"));
        const QVariantMap f = achaNo(m, "20");
        QVERIFY(!f.isEmpty());
        QVERIFY(!f.value("conectado").toBool());
        QCOMPARE(f.value("pai").toString(), QString("1"));
        QCOMPARE(f.value("nivel").toInt(), 1);
        QCOMPARE(m.totalConectados(), 0);
        QVERIFY(m.salasConectadas().isEmpty());

        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]}})"), 43000);
        QCOMPARE(m.historico().at(0).toMap().value("texto").toString(), QString("A voltou após 42,0 s fora"));
        QCOMPARE(m.historico().at(0).toMap().value("tipo").toString(), QString("voltou"));
        QCOMPARE(m.nos().size(), 2);
        QVERIFY(achaNo(m, "20").value("conectado").toBool());
    }

    void penduradoReconectaPorOutroCaminho()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20,"subs":[{"nodeId":30}]},{"nodeId":40}]},)"
                                R"("nomes":{"20":"A","30":"B","40":"C"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":40}]}})"), 1000);
        QVERIFY(textos(m).contains("A desconectou"));
        QVERIFY(textos(m).contains("B caiu junto (estava ligada em A)"));
        QVERIFY(!achaNo(m, "30").value("conectado").toBool());
        QCOMPARE(achaNo(m, "30").value("pai").toString(), QString("20"));
        QCOMPARE(achaNo(m, "30").value("nivel").toInt(), 2);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":40,"subs":[{"nodeId":30}]}]}})"), 7200);
        QCOMPARE(textos(m).at(0), QString("B reconectada por outro caminho em 6,2 s (via C)"));
        QVERIFY(achaNo(m, "30").value("conectado").toBool());
        QVERIFY(!achaNo(m, "20").isEmpty());
    }

    void penduradoVoltaPeloMesmoPai()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20,"subs":[{"nodeId":30}]},{"nodeId":40}]},)"
                                R"("nomes":{"20":"A","30":"B","40":"C"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":40}]}})"), 1000);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20,"subs":[{"nodeId":30}]},{"nodeId":40}]}})"), 9000);
        QVERIFY(textos(m).contains("B reconectada em 8,0 s (via A)"));
        QVERIFY(textos(m).contains("A voltou após 8,0 s fora"));
    }

    void noNovoConecta()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":50}]},"nomes":{"50":"N"}})"), 500);
        QCOMPARE(m.historico().size(), 1);
        QCOMPARE(textos(m).at(0), QString("N conectou"));
        QCOMPARE(m.historico().at(0).toMap().value("tipo").toString(), QString("conectou"));
    }

    void primeiraTopologiaSemHistorico()
    {
        EstadoMalha m;
        m.receberTopologia(topo(kArvore), 0);
        QVERIFY(m.historico().isEmpty());
        m.limpar();
        m.receberTopologia(topo(kArvore), 100);
        QVERIFY(m.historico().isEmpty());
    }

    void fantasmaSomeDepoisDe5s()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1}})"), 1000);
        QSignalSpy spy(&m, &EstadoMalha::mudou);
        m.tick(5999);
        QVERIFY(!achaNo(m, "20").isEmpty());
        QCOMPARE(spy.count(), 0);
        m.tick(6000);
        QVERIFY(achaNo(m, "20").isEmpty());
        QCOMPARE(spy.count(), 1);
        m.tick(7000);
        QCOMPARE(spy.count(), 1);
    }

    void quedaEsquecidaDepoisDe5min()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1}})"), 1000);
        m.tick(6000);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]}})"), 301000);
        QCOMPARE(textos(m).at(0), QString("A conectou"));
    }

    void voltaAntesDos5sRemoveFantasma()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1}})"), 1000);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]}})"), 2000);
        QCOMPARE(m.nos().size(), 2);
        QVERIFY(achaNo(m, "20").value("conectado").toBool());
        QCOMPARE(textos(m).at(0), QString("A voltou após 1,0 s fora"));
    }

    void historicoLimitadoA20()
    {
        EstadoMalha m;
        const QJsonObject com = topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})");
        const QJsonObject sem = topo(R"({"arvore":{"nodeId":1}})");
        m.receberTopologia(com, 0);
        for (int i = 1; i <= 25; ++i)
            m.receberTopologia(i % 2 ? sem : com, i * 1000);
        QCOMPARE(m.historico().size(), 20);
        QCOMPARE(textos(m).at(0), QString("A desconectou")); // i=25 (ímpar) é queda
    }

    void horaNoFormato()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1}})"), 1000);
        QVERIFY(QRegularExpression("^\\d\\d:\\d\\d:\\d\\d$")
                    .match(m.historico().at(0).toMap().value("hora").toString()).hasMatch());
    }

    void limparApagaFantasmasMasMantemHistorico()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1}})"), 1000);
        m.limpar();
        QVERIFY(m.nos().isEmpty());
        QCOMPARE(m.historico().size(), 1);
    }

    void noSemNodeIdValidoEIgnorado()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20},{"foo":1},{"nodeId":"x"}]}})"), 0);
        QCOMPARE(campo(m, "nodeId"), (QStringList{"1", "20"}));
    }

    void historicoTemSeqCrescente()
    {
        EstadoMalha m;
        const QJsonObject com = topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"nomes":{"20":"A"}})");
        const QJsonObject sem = topo(R"({"arvore":{"nodeId":1}})");
        m.receberTopologia(com, 0);
        m.receberTopologia(sem, 1000);
        m.receberTopologia(com, 2000);
        const QVariantList h = m.historico(); // mais novo primeiro
        QCOMPARE(h.size(), 2);
        QVERIFY(h.at(0).toMap().contains("seq"));
        QVERIFY(h.at(0).toMap().value("seq").toLongLong() > h.at(1).toMap().value("seq").toLongLong());
    }

    void idDuplicadoContaUmaVez()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":30,"subs":[{"nodeId":20}]}]},"nomes":{"20":"A","30":"B"}})"), 0);
        QCOMPARE(m.totalConectados(), 2);
        QCOMPARE(campo(m, "nodeId"), (QStringList{"1", "20", "30"}));
        QCOMPARE(campo(m, "pai"), (QStringList{"", "1", "1"}));
    }

    // ---- RSSI de cada enlace (mapa "rssi" da Topologia, formato v1.1) ----

private:
    // "rssi" do nó, ou "sem" quando não tem valor (temRssi falso e rssi 0).
    static QString rssiDe(EstadoMalha &m, const QString &id)
    {
        const QVariantMap n = achaNo(m, id);
        if (n.isEmpty())
            return QStringLiteral("ausente");
        if (!n.contains("temRssi") || !n.contains("rssi"))
            return QStringLiteral("sem campos");
        if (!n.value("temRssi").toBool())
            return n.value("rssi").toInt() == 0 ? QStringLiteral("sem") : QStringLiteral("inconsistente");
        return QString::number(n.value("rssi").toInt());
    }

private slots:
    void rssiDoMapaViraCampoDoNo()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":30,"subs":[{"nodeId":40}]},{"nodeId":20}]},)"
                                R"("nomes":{"20":"A","30":"B","40":"C"},"rssi":{"20":-58,"40":-71}})"), 0);
        QCOMPARE(rssiDe(m, "20"), QString("-58"));
        QCOMPARE(rssiDe(m, "30"), QString("sem"));
        QCOMPARE(rssiDe(m, "40"), QString("-71"));
        QCOMPARE(rssiDe(m, "1"), QString("sem"));
    }

    void topologiaSemRssiFicaSemValor()
    {
        EstadoMalha m;
        m.receberTopologia(topo(kArvore), 0);
        for (const char *id : {"1", "20", "30", "40"})
            QCOMPARE(rssiDe(m, id), QString("sem"));
        // Resto igual ao de hoje.
        QCOMPARE(campo(m, "nodeId"), (QStringList{"1", "20", "30", "40"}));
        QCOMPARE(campo(m, "nome"), (QStringList{"Ponte", "A", "B", "C"}));
    }

    void rssiDeNoDesconhecidoIgnorado()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"rssi":{"999":-60,"20":-50}})"), 0);
        QCOMPARE(m.nos().size(), 2);
        QCOMPARE(rssiDe(m, "999"), QString("ausente"));
        QCOMPARE(rssiDe(m, "20"), QString("-50"));
        // O nó aparece depois, mas sem valor nessa Topologia: continua sem.
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":999}]},"rssi":{"20":-50}})"), 3000);
        QCOMPARE(rssiDe(m, "999"), QString("sem"));
    }

    void rssiQueSomeVoltaASemValor()
    {
        EstadoMalha m;
        const QString arv = R"("arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":30}]})";
        m.receberTopologia(topo("{" + arv + R"(,"rssi":{"20":-58,"30":-81}})"), 0);
        QCOMPARE(rssiDe(m, "20"), QString("-58"));
        QCOMPARE(rssiDe(m, "30"), QString("-81"));
        m.receberTopologia(topo("{" + arv + R"(,"rssi":{"30":-79}})"), 3000);
        QCOMPARE(rssiDe(m, "20"), QString("sem"));
        QCOMPARE(rssiDe(m, "30"), QString("-79"));
        m.receberTopologia(topo("{" + arv + R"(,"rssi":{}})"), 6000);
        QCOMPARE(rssiDe(m, "30"), QString("sem"));
        m.receberTopologia(topo("{" + arv + R"(,"rssi":{"20":-60}})"), 9000);
        m.receberTopologia(topo("{" + arv + "}"), 12000); // ponte antiga: sem o campo
        QCOMPARE(rssiDe(m, "20"), QString("sem"));
    }

    void fantasmaNaoMostraRssi()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":30}]},"rssi":{"20":-60,"30":-65}})"), 0);
        // 20 caiu, mas a ponte ainda guarda o valor dele (até 60 s).
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":30}]},"rssi":{"20":-60,"30":-65}})"), 1000);
        const QVariantMap f = achaNo(m, "20");
        QVERIFY(!f.isEmpty());
        QVERIFY(!f.value("conectado").toBool());
        QCOMPARE(rssiDe(m, "20"), QString("sem"));
        QCOMPARE(rssiDe(m, "30"), QString("-65"));
    }

    void rssiDaPonteIgnorado()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"rssi":{"1":-40,"20":-45}})"), 0);
        QCOMPARE(rssiDe(m, "1"), QString("sem"));
        QCOMPARE(rssiDe(m, "20"), QString("-45"));
    }

    void rssiInvalidoIgnorado()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":30},{"nodeId":40},)"
                                R"({"nodeId":50},{"nodeId":60},{"nodeId":70},{"nodeId":80}]},)"
                                R"("rssi":{"20":"-60","30":0,"40":5,"50":-101,"60":-100,"70":-1,"80":-61.6}})"), 0);
        QCOMPARE(rssiDe(m, "20"), QString("sem"));
        QCOMPARE(rssiDe(m, "30"), QString("sem"));
        QCOMPARE(rssiDe(m, "40"), QString("sem"));
        QCOMPARE(rssiDe(m, "50"), QString("sem"));
        QCOMPARE(rssiDe(m, "60"), QString("-100"));
        QCOMPARE(rssiDe(m, "70"), QString("-1"));
        QCOMPARE(rssiDe(m, "80"), QString("-62"));

        // "rssi" que não é objeto: como se não viesse.
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"rssi":[-60]})"), 3000);
        QCOMPARE(rssiDe(m, "20"), QString("sem"));
    }

    void rssiComNodeIdGrande()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":3054896521}]},"rssi":{"3054896521":-72}})"), 0);
        QCOMPARE(rssiDe(m, "3054896521"), QString("-72"));
    }

    void rssiNovoAvisaMudou()
    {
        EstadoMalha m;
        const QString arv = R"("arvore":{"nodeId":1,"subs":[{"nodeId":20}]})";
        m.receberTopologia(topo("{" + arv + R"(,"rssi":{"20":-60}})"), 0);
        QSignalSpy spy(&m, &EstadoMalha::mudou);
        m.receberTopologia(topo("{" + arv + R"(,"rssi":{"20":-75}})"), 3000);
        QCOMPARE(spy.count(), 1);
        QCOMPARE(rssiDe(m, "20"), QString("-75"));
    }

    void limparApagaRssi()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"rssi":{"20":-60}})"), 0);
        m.limpar();
        QVERIFY(m.nos().isEmpty());
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]}})"), 1000);
        QCOMPARE(rssiDe(m, "20"), QString("sem"));
    }

    // ---- SNR (mapa "snr", só nós ESP32 mandam; dB, pode ser fracionário) ----

private:
    static QString snrDe(EstadoMalha &m, const QString &id)
    {
        const QVariantMap n = achaNo(m, id);
        if (n.isEmpty())
            return QStringLiteral("ausente");
        if (!n.contains("temSnr") || !n.contains("snr"))
            return QStringLiteral("sem campos");
        if (!n.value("temSnr").toBool())
            return n.value("snr").toInt() == 0 ? QStringLiteral("sem") : QStringLiteral("inconsistente");
        return QString::number(n.value("snr").toInt());
    }

private slots:
    void snrDoMapaArredondado()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":30},{"nodeId":40}]},)"
                                R"("rssi":{"20":-61,"30":-70},"snr":{"20":24.4,"40":31.6,"999":20}})"), 0);
        QCOMPARE(snrDe(m, "20"), QString("24"));
        QCOMPARE(snrDe(m, "30"), QString("sem"));   // ESP8266: só RSSI
        QCOMPARE(snrDe(m, "40"), QString("32"));    // SNR sem RSSI também vale
        QCOMPARE(snrDe(m, "1"), QString("sem"));
        QCOMPARE(m.nos().size(), 4);                // nodeId desconhecido ignorado
        QCOMPARE(rssiDe(m, "40"), QString("sem"));
    }

    void semMapaSnrFicaSemValor()
    {
        EstadoMalha m;
        const QString arv = R"("arvore":{"nodeId":1,"subs":[{"nodeId":20},{"nodeId":30}]})";
        m.receberTopologia(topo("{" + arv + R"(,"rssi":{"20":-61}})"), 0);
        QCOMPARE(snrDe(m, "20"), QString("sem"));
        QCOMPARE(rssiDe(m, "20"), QString("-61"));
        m.receberTopologia(topo("{" + arv + R"(,"snr":{"20":18,"30":"x"}})"), 3000);
        QCOMPARE(snrDe(m, "20"), QString("18"));
        QCOMPARE(snrDe(m, "30"), QString("sem"));
        m.receberTopologia(topo("{" + arv + "}"), 6000); // sumiu: volta a sem valor
        QCOMPARE(snrDe(m, "20"), QString("sem"));
    }

    void fantasmaNaoMostraSnr()
    {
        EstadoMalha m;
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1,"subs":[{"nodeId":20}]},"snr":{"20":25}})"), 0);
        m.receberTopologia(topo(R"({"arvore":{"nodeId":1},"snr":{"20":25}})"), 1000);
        QVERIFY(!achaNo(m, "20").value("conectado").toBool());
        QCOMPARE(snrDe(m, "20"), QString("sem"));
    }
};

QTEST_GUILESS_MAIN(TstEstadoMalha)
#include "tst_estadomalha.moc"
