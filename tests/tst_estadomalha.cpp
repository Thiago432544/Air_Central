#include <QtTest>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>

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
};

QTEST_GUILESS_MAIN(TstEstadoMalha)
#include "tst_estadomalha.moc"
