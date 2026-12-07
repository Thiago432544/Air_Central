#ifndef PACOTESSINC_H
#define PACOTESSINC_H

#include <QJsonObject>
#include <QList>
#include <QStringList>

// Monta os pacotes da sincronização (botão ⏱) que vão para os nós, sem o
// pacote da hora: para cada sala, Clear_Memory, um Add_Code por código IR
// que a sala usa (o último de cada comando; ver CodigosIR::codigosDaSala) e um
// Add_Schedule por agendamento. "codigos" é o codes.json já no formato por sala.
//
// Salas: as que têm agendamentos e, além delas, as de "salasExtras" (as salas
// da lista). Sem as extras, uma sala sem agendamento nunca recebia os códigos
// e o liga/desliga manual não disparava o IR no nó.
QList<QJsonObject> montarPacotesSinc(const QJsonObject &agendamentos,
                                     const QJsonObject &codigos,
                                     const QStringList &salasExtras);

#endif // PACOTESSINC_H
