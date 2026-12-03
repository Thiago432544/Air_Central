#include "senddata.h"

SendData::SendData(QSerialPort *portaSerial, QObject *parent)
    : QObject(parent), serial(portaSerial)
{
    timerFila = new QTimer(this);
    connect(timerFila, &QTimer::timeout, this, &SendData::process_data);

    relogio.start();
    timerReenvio = new QTimer(this);
    connect(timerReenvio, &QTimer::timeout, this, &SendData::checar_pendentes);
}

void SendData::send_command_status(QString idEsp, QString status)
{
    QJsonObject cmd;
    cmd["command"] = "Dispatch";
    cmd["id"]      = idEsp;
    cmd["status"]  = status;

    cmd["name"]    = (status == "Ligado") ? "Ligar" : "Desligar";

    send_reliable(cmd);
}

void SendData::send_command_temp(QString idEsp, QString temperatura)
{
    QJsonObject cmd;
    cmd["command"] = "Dispatch";
    cmd["id"]      = idEsp;
    // Número, não texto: o nó lê "temp" com as<int>(), que devolve 0 para texto.
    cmd["temp"]    = temperatura.toInt();

    // O nome continua texto: é o nome do arquivo do código na flash ("22").
    cmd["name"]    = temperatura;

    send_reliable(cmd);
}

void SendData::require_espID_change(const QString idEsp, const QString newId)
{
    QJsonObject jsonRequest;
    jsonRequest["command"] = "Change_ID";
    jsonRequest["id"] = idEsp;
    jsonRequest["new_id"] = newId;

    send_data(jsonRequest);
}

void SendData::requireEspsId()
{
    QJsonObject jsonRequest;
    jsonRequest["command"] = "Require_IDs";
    send_data(jsonRequest);
    qDebug() << "Classe SendData requisitou IDs";
}

void SendData::request_topologia()
{
    if (!serial || !serial->isOpen()) {
        return;
    }
    // Linha curta direto na porta, sem o qDebug do send_data (o poll é de 3 s).
    serial->write("{\"command\":\"Topologia\"}\n");
}

void SendData::require_ir_read()
{
    QJsonObject jsonRequest;
    jsonRequest["command"] = "Require_IR";
    send_data(jsonRequest);
    qDebug() << "Classe SendData requisitou leitura de infravermelho";
}

QJsonObject SendData::build_time_command() const
{
    // Epoch UTC; o nó converte para o horário local com a TZ configurada nele.
    QJsonObject cmdTime;
    cmdTime["command"] = "Sync_Time";
    cmdTime["timestamp"] = QDateTime::currentSecsSinceEpoch();
    return cmdTime;
}

void SendData::send_time()
{
    // Depois de uma queda de energia todos os nós pedem a hora ao mesmo tempo;
    // um único broadcast a cada 10 s atende todos.
    qint64 agora = QDateTime::currentSecsSinceEpoch();
    if (agora - ultimoEnvioHora < 10) {
        return;
    }
    ultimoEnvioHora = agora;

    send_data(build_time_command());
}

void SendData::send_data(QJsonObject jsonCommand)
{
    QJsonDocument doc(jsonCommand);
    QByteArray data = doc.toJson(QJsonDocument::Compact);
    data.append('\n');

    if (serial && serial->isOpen()) {
        serial->write(data);
        qDebug() << "Classe SendData disparou:" << data;
    } else {
        qDebug() << "Erro: Tentando enviar";
        emit errorOccurred("Falha ao enviar: A porta serial não está conectada ou aberta.");
    }
}

// =======================================================================
// Entrega confiável (tarefa 2)
// =======================================================================
// A mensagem sai com "seq" e fica em "pendentes" até o nó devolver o mesmo
// seq no Ack. Um timer único varre os pendentes: sem Ack no prazo, reenvia a
// MESMA mensagem; depois de kMaxTentativas, desiste e emite deliveryFailed.
void SendData::send_reliable(QJsonObject jsonCommand)
{
    // Sem porta aberta não há o que confirmar: send_data já avisa o usuário.
    if (!serial || !serial->isOpen()) {
        send_data(jsonCommand);
        return;
    }

    const QString id = jsonCommand["id"].toString();

    // Um comando novo para a mesma sala substitui o anterior que ainda espera Ack:
    // reenviar o antigo depois do novo desfaria o que o usuário acabou de pedir.
    for (auto it = pendentes.begin(); it != pendentes.end();) {
        if (it->id == id) {
            qDebug() << "Comando seq" << it.key() << "substituído por um mais novo para" << id;
            it = pendentes.erase(it);
        } else {
            ++it;
        }
    }

    const int seq = proximoSeq++;
    jsonCommand["seq"] = seq;

    QString rotulo = jsonCommand["name"].toString();
    if (rotulo.isEmpty()) rotulo = jsonCommand["command"].toString();

    const qint64 agora = relogio.elapsed();
    pendentes.insert(seq, Pendente{jsonCommand, id, rotulo, 1, agora, agora + kPrazoMs, agora});

    send_data(jsonCommand);

    if (!timerReenvio->isActive()) {
        timerReenvio->start(kTickMs);
    }
}

void SendData::checar_pendentes()
{
    if (pendentes.isEmpty()) {
        timerReenvio->stop();
        return;
    }

    // Porta fechada no meio das tentativas: não adianta reenviar.
    const bool portaAberta = serial && serial->isOpen();
    const qint64 agora = relogio.elapsed();

    QList<QPair<QString, QString>> falhas;  // (id, rótulo) para emitir depois do laço

    for (auto it = pendentes.begin(); it != pendentes.end();) {
        if (!portaAberta) {
            falhas.append({it->id, it->rotulo});
            it = pendentes.erase(it);
            continue;
        }
        if (agora < it->prazo) {
            ++it;
            continue;
        }
        if (it->tentativas >= kMaxTentativas) {
            qInfo().noquote() << QString("[RTT] %1 \"%2\" seq %3: SEM RESPOSTA depois de %4 tentativas (%5 ms)")
                                     .arg(it->id, it->rotulo).arg(it.key()).arg(it->tentativas)
                                     .arg(agora - it->enviadoEm);
            falhas.append({it->id, it->rotulo});
            it = pendentes.erase(it);
            continue;
        }
        // Reenvia a MESMA mensagem, com o MESMO seq: é isso que permite ao nó
        // reconhecer a duplicata e não disparar o IR de novo.
        it->tentativas++;
        it->prazo = agora + kPrazoMs;
        it->ultimoEnvio = agora;
        qInfo().noquote() << QString("[RTT] %1 \"%2\" seq %3: sem Ack em %4 ms, reenviando (tentativa %5/%6)")
                                 .arg(it->id, it->rotulo).arg(it.key()).arg(kPrazoMs)
                                 .arg(it->tentativas).arg(kMaxTentativas);
        send_data(it->mensagem);
        ++it;
    }

    if (pendentes.isEmpty()) {
        timerReenvio->stop();
    }
    for (const auto &f : falhas) {
        emit deliveryFailed(f.first, f.second);
    }
}

void SendData::on_ack(QString de, int seq)
{
    auto it = pendentes.find(seq);
    if (it == pendentes.end()) {
        // Ack atrasado, repetido ou de um comando substituído: só ignora.
        qDebug() << "Ack ignorado (seq" << seq << "não está pendente), de" << de;
        return;
    }
    if (it->id != de) {
        qDebug() << "Aviso: Ack do seq" << seq << "veio de" << de << "mas o comando era para" << it->id;
    }

    // RTT total: do primeiro envio até o Ack (é o que o usuário espera).
    // RTT da tentativa: só da última transmissão, o tempo de ida e volta da rede
    // (central -> ponte -> nó -> ponte -> central) quando houve reenvio.
    const qint64 agora = relogio.elapsed();
    const int rtt = int(agora - it->enviadoEm);
    const int rttTentativa = int(agora - it->ultimoEnvio);
    if (it->tentativas == 1) {
        qInfo().noquote() << QString("[RTT] %1 \"%2\" seq %3: Ack em %4 ms")
                                 .arg(de, it->rotulo).arg(seq).arg(rtt);
    } else {
        qInfo().noquote() << QString("[RTT] %1 \"%2\" seq %3: Ack em %4 ms no total, %5 tentativas (a última levou %6 ms)")
                                 .arg(de, it->rotulo).arg(seq).arg(rtt).arg(it->tentativas).arg(rttTentativa);
    }

    const QString id = it->id;
    const QString rotulo = it->rotulo;
    pendentes.erase(it);
    if (pendentes.isEmpty()) {
        timerReenvio->stop();
    }
    emit deliveryConfirmed(id, rotulo, rtt);
}

void SendData::sinc_esp_data()
{
    filaDeMensagens.clear();

    // ---------------------------------------------------------
    // PASSO 1: Empacotar a Hora Atual (Timestamp Unix)
    // ---------------------------------------------------------
    filaDeMensagens.enqueue(build_time_command());

    // ---------------------------------------------------------
    // PASSO 2: Empacotar os Códigos IR e Agendamentos
    // ---------------------------------------------------------
    QFile fileAgendamentos("agendamentos.json");
    QFile fileCodes("codes.json");

    if (fileAgendamentos.open(QIODevice::ReadOnly) && fileCodes.open(QIODevice::ReadOnly)) {

        QJsonObject rootAgendamentos = QJsonDocument::fromJson(fileAgendamentos.readAll()).object();
        QJsonObject objCodes = QJsonDocument::fromJson(fileCodes.readAll()).object();

        fileAgendamentos.close();
        fileCodes.close();

        for (auto it = rootAgendamentos.begin(); it != rootAgendamentos.end(); ++it) {
            QString idEsp = it.key();
            QJsonArray rotinas = it.value().toArray();

            // Manda a ESP limpar a memória antes de receber os dados novos
            QJsonObject cmdClear;
            cmdClear["command"] = "Clear_Memory";
            cmdClear["id"] = idEsp;
            filaDeMensagens.enqueue(cmdClear);

            // =========================================================
            // NOVA LÓGICA: Envia TODOS os códigos disponíveis no sistema
            // para a Flash do ESP, garantindo o funcionamento manual.
            // =========================================================
            for (auto itCode = objCodes.begin(); itCode != objCodes.end(); ++itCode) {
                QString nomeCodigo = itCode.key();
                QJsonArray rawArray = itCode.value().toArray();

                if (!rawArray.isEmpty()) {
                    QJsonObject cmdCode;
                    cmdCode["command"] = "Add_Code";
                    cmdCode["id"] = idEsp;
                    cmdCode["name"] = nomeCodigo;

                    // Pega o último código gravado
                    cmdCode["raw"] = rawArray.last().toString();

                    filaDeMensagens.enqueue(cmdCode);
                }
            }

            // =========================================================
            // Envia apenas os horários dos agendamentos
            // =========================================================
            for (int i = 0; i < rotinas.size(); ++i) {
                QJsonObject rotina = rotinas[i].toObject();

                QString acao = rotina["acao"].toString();
                QString temp = rotina["temp"].toString();
                QString nomeCodigo = (acao == "Ligar" && temp != "--") ? temp : acao;

                QString diaStr = rotina["dia"].toString();
                int diaNumero = 0;

                if (diaStr == "Dom") diaNumero = 0;
                else if (diaStr == "Seg") diaNumero = 1;
                else if (diaStr == "Ter") diaNumero = 2;
                else if (diaStr == "Qua") diaNumero = 3;
                else if (diaStr == "Qui") diaNumero = 4;
                else if (diaStr == "Sex") diaNumero = 5;
                else if (diaStr == "Sab") diaNumero = 6;

                QJsonObject cmdSchedule;
                cmdSchedule["command"] = "Add_Schedule";
                cmdSchedule["id"] = idEsp;
                cmdSchedule["dia"] = diaNumero;
                cmdSchedule["hora"] = rotina["hora"].toString();
                cmdSchedule["code"] = nomeCodigo;

                filaDeMensagens.enqueue(cmdSchedule);
            }
        }
    } else {
        qDebug() << "Aviso: Não foi possível ler agendamentos.json ou codes.json";
    }

    // ---------------------------------------------------------
    // PASSO 3: Iniciar o Disparo
    // ---------------------------------------------------------
    if (!filaDeMensagens.isEmpty()) {
        qDebug() << "Iniciando envio de" << filaDeMensagens.size() << "pacotes...";

        emit syncStarted(filaDeMensagens.size());

        timerFila->start(350);

    } else {
        emit syncFinished();
    }
}

void SendData::process_data()
{
    if (filaDeMensagens.isEmpty()) {
        timerFila->stop();
        qDebug() << "Sincronização concluída com sucesso!";

        emit syncFinished();
        return;
    }

    QJsonObject pacote = filaDeMensagens.dequeue();
    send_data(pacote);

    emit syncProgress(filaDeMensagens.size());
}