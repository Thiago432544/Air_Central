#include "pacotessinc.h"

#include <QJsonArray>

static int numeroDoDia(const QString &dia)
{
    static const QStringList dias = {"Dom", "Seg", "Ter", "Qua", "Qui", "Sex", "Sab"};
    const int i = dias.indexOf(dia);
    return i < 0 ? 0 : i;
}

QList<QJsonObject> montarPacotesSinc(const QJsonObject &agendamentos,
                                     const QJsonObject &codigos,
                                     const QStringList &salasExtras)
{
    QStringList salas = agendamentos.keys();
    for (const QString &sala : salasExtras) {
        if (!sala.isEmpty() && !salas.contains(sala))
            salas.append(sala);
    }

    QList<QJsonObject> pacotes;

    for (const QString &idEsp : salas) {
        const QJsonArray rotinas = agendamentos.value(idEsp).toArray();

        // Manda a ESP limpar a memória antes de receber os dados novos
        QJsonObject cmdClear;
        cmdClear["command"] = "Clear_Memory";
        cmdClear["id"] = idEsp;
        pacotes.append(cmdClear);

        // Todos os códigos do sistema vão para a flash do nó, para o
        // liga/desliga manual funcionar.
        for (auto itCode = codigos.begin(); itCode != codigos.end(); ++itCode) {
            const QJsonArray rawArray = itCode.value().toArray();
            if (rawArray.isEmpty())
                continue;

            QJsonObject cmdCode;
            cmdCode["command"] = "Add_Code";
            cmdCode["id"] = idEsp;
            cmdCode["name"] = itCode.key();
            cmdCode["raw"] = rawArray.last().toString(); // o último código gravado
            pacotes.append(cmdCode);
        }

        // Só os horários dos agendamentos
        for (const QJsonValue &v : rotinas) {
            const QJsonObject rotina = v.toObject();
            const QString acao = rotina["acao"].toString();
            const QString temp = rotina["temp"].toString();

            QJsonObject cmdSchedule;
            cmdSchedule["command"] = "Add_Schedule";
            cmdSchedule["id"] = idEsp;
            cmdSchedule["dia"] = numeroDoDia(rotina["dia"].toString());
            cmdSchedule["hora"] = rotina["hora"].toString();
            cmdSchedule["code"] = (acao == "Ligar" && temp != "--") ? temp : acao;
            pacotes.append(cmdSchedule);
        }
    }

    return pacotes;
}
