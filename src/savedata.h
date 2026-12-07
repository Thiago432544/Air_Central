#ifndef SAVEDATA_H
#define SAVEDATA_H

#include <QObject>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <QProcess>

#include "codigosir.h"

#define ARQUIVO_AGENDAMENTOS "agendamentos.json"

using namespace std;

class SaveData: public QObject
{
    Q_OBJECT

public:
    SaveData();

    // Códigos IR por sala (ver codigosir.h). sala = CodigosIR::kPadrao
    // ("_padrao") vale para as salas sem código próprio.
    void save_code(const QString &sala, const QString &comando, const QString &codigo);

    Q_INVOKABLE void delete_data(const QString &sala, const QString &comando);

    Q_INVOKABLE void delete_all_data(const QString &sala);

    Q_INVOKABLE int get_command_count(const QString &sala, const QString &comando);

    Q_INVOKABLE void adicionar_regra(QString idEsp, QString hora, QString acao, QString temp, QString dia);

    Q_INVOKABLE void importar_saci(const QString &centroId = "CI", int tempPadrao = 22);

    Q_INVOKABLE void remover_regra(QString idEsp, int index);

    Q_INVOKABLE QString obter_regras(QString idEsp);

    // Todas as regras de todas as salas: {"<sala>": [{dia,hora,acao,temp}, ...]}; "{}" se não houver.
    Q_INVOKABLE QString obter_todas_regras();

signals:
    void codes_size_changed();
    void agendamentos_atualizados();

private:
    QJsonObject data; // codes.json, formato por sala

    void gravar_codigos();

    QJsonObject ler_arquivo();
    void salvar_arquivo(const QJsonObject &jsonObj);
};

#endif // SAVEDATA_H