#include "savedata.h"

SaveData::SaveData()
{
    QFile fileCodes("codes.json");

    if (fileCodes.exists()) {
        if (fileCodes.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QByteArray dadosSalvos = fileCodes.readAll();
            fileCodes.close();
            QJsonDocument documento = QJsonDocument::fromJson(dadosSalvos);

            if (!documento.isNull() && documento.isObject())
                this->data = documento.object();
        }

        // codes.json antigo (um conjunto só para todas as salas): vira o padrão.
        const QJsonObject migrado = CodigosIR::migrar(this->data);
        if (migrado != this->data) {
            this->data = migrado;
            gravar_codigos();
            qDebug() << "codes.json convertido para códigos por sala (os antigos viraram o padrão)";
        }
    } else {
        gravar_codigos();
        qDebug() << "Arquivo codes.json criado";
    }

    QFile fileAgendamentos(ARQUIVO_AGENDAMENTOS);

    if (!fileAgendamentos.exists()) {
        if (fileAgendamentos.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QJsonObject rootVazio;
            QJsonDocument docVazio(rootVazio);

            fileAgendamentos.write(docVazio.toJson(QJsonDocument::Indented));
            fileAgendamentos.close();

            qDebug() << "Arquivo de agendamentos criado com sucesso na inicialização!";
        } else {
            qDebug() << "Erro ao criar o arquivo de agendamentos inicial!";
        }
    }
}

void SaveData::gravar_codigos()
{
    QFile file("codes.json");
    if (file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        file.write(QJsonDocument(this->data).toJson(QJsonDocument::Indented));
        file.close();
    } else {
        qDebug() << "Erro ao salvar o arquivo codes.json";
    }
}

void SaveData::save_code(const QString &sala, const QString &comando, const QString &codigo)
{
    const QJsonObject novo = CodigosIR::adicionar(this->data, sala, comando, codigo);
    if (novo == this->data) {
        qDebug() << "O código recebido já estava salvo para" << sala << comando << ". Ignorado.";
        return;
    }

    this->data = novo;
    gravar_codigos();
    qDebug() << "Código de" << comando << "salvo para" << sala;
    emit codes_size_changed();
}

void SaveData::delete_data(const QString &sala, const QString &comando)
{
    if (CodigosIR::contar(this->data, sala, comando) == 0) {
        qDebug() << "O comando" << comando << "de" << sala << "já está sem códigos.";
        return;
    }

    this->data = CodigosIR::apagarUltimo(this->data, sala, comando);
    gravar_codigos();
    qDebug() << "Último código de" << comando << "de" << sala << "apagado.";
    emit codes_size_changed();
}

void SaveData::delete_all_data(const QString &sala)
{
    this->data = CodigosIR::apagarSala(this->data, sala);
    gravar_codigos();
    qDebug() << "Códigos de" << sala << "apagados.";
    emit codes_size_changed();
}

int SaveData::get_command_count(const QString &sala, const QString &comando)
{
    return CodigosIR::contar(this->data, sala, comando);
}

QJsonObject SaveData::ler_arquivo()
{
    QFile file(ARQUIVO_AGENDAMENTOS);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return QJsonObject();
    }

    QByteArray fileData = file.readAll();
    file.close();

    QJsonDocument doc = QJsonDocument::fromJson(fileData);
    if (doc.isNull() || !doc.isObject()) {
        return QJsonObject();
    }

    return doc.object();
}

void SaveData::salvar_arquivo(const QJsonObject &jsonObj)
{
    QFile file(ARQUIVO_AGENDAMENTOS);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qDebug() << "Erro ao salvar o arquivo de agendamentos!";
        return;
    }

    QJsonDocument doc(jsonObj);
    file.write(doc.toJson(QJsonDocument::Indented));
    file.close();
}

void SaveData::adicionar_regra(QString idEsp, QString hora, QString acao, QString temp, QString dia)
{
    QJsonObject rootObj = ler_arquivo();
    QJsonArray regrasArray;

    if (rootObj.contains(idEsp)) {
        regrasArray = rootObj[idEsp].toArray();
    }

    QJsonObject novaRegra;
    novaRegra["dia"]  = dia;
    novaRegra["hora"] = hora;
    novaRegra["acao"] = acao;
    novaRegra["temp"] = temp;

    regrasArray.append(novaRegra);
    rootObj[idEsp] = regrasArray;

    salvar_arquivo(rootObj);
    qDebug() << "Regra adicionada com sucesso para" << idEsp << ":" << novaRegra;
}

void SaveData::remover_regra(QString idEsp, int index)
{
    QJsonObject rootObj = ler_arquivo();

    if (rootObj.contains(idEsp)) {
        QJsonArray regrasArray = rootObj[idEsp].toArray();

        if (index >= 0 && index < regrasArray.size()) {
            regrasArray.removeAt(index);
            rootObj[idEsp] = regrasArray;
            salvar_arquivo(rootObj);
            qDebug() << "Regra no índice" << index << "removida de" << idEsp;
        }
    }
}

QString SaveData::obter_regras(QString idEsp)
{
    QJsonObject rootObj = ler_arquivo();

    if (rootObj.contains(idEsp)) {
        QJsonArray regrasArray = rootObj[idEsp].toArray();
        QJsonDocument doc(regrasArray);
        return QString(doc.toJson(QJsonDocument::Compact));
    }

    return "[]";
}

QString SaveData::obter_todas_regras()
{
    return QString::fromUtf8(QJsonDocument(ler_arquivo()).toJson(QJsonDocument::Compact));
}

void SaveData::importar_saci(const QString &centroId, int tempPadrao)
{
    qDebug() << "Disparando automação do script Python saci_ci.py...";

    QProcess *process = new QProcess(this);
    QStringList argumentos;

    argumentos << "saci_ci.py"
               << "--id" << centroId
               << "--temp" << QString::number(tempPadrao)
               << "--out" << ARQUIVO_AGENDAMENTOS;

    QObject::connect(process, QOverload<int, QProcess::ExitStatus>::of(&QProcess::finished),
                     [this, process](int exitCode, QProcess::ExitStatus exitStatus) {
                         if (exitCode == 0 && exitStatus == QProcess::NormalExit) {
                             qDebug() << "Script SACI executado com sucesso. JSON atualizado.";
                             emit agendamentos_atualizados();
                         } else {
                             qDebug() << "Erro crítico ou timeout ao rodar o script Python. Código de saída:" << exitCode;
                             qDebug() << "LOG DE ERRO DO PYTHON:" << process->readAllStandardError();
                         }
                         process->deleteLater();
                     });

#ifdef Q_OS_WIN
    QString pythonCmd = "python";
#else
    QString pythonCmd = "python3";
#endif

    process->start(pythonCmd, argumentos);
}