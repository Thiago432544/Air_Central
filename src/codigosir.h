#ifndef CODIGOSIR_H
#define CODIGOSIR_H

#include <QJsonObject>
#include <QString>

// Códigos IR por sala (conteúdo do codes.json).
//
// Formato: { "<sala>": { "<comando>": ["raw", ...], ... }, ... }
// A sala especial kPadrao ("_padrao") vale para todas as salas que não têm
// código próprio para aquele comando. Cada comando guarda uma lista: o último
// código gravado é o que vai para o nó.
//
// O formato antigo era um único conjunto para todas as salas
// ({ "<comando>": [...] }); migrar() o transforma no conjunto padrão.
namespace CodigosIR {

inline const QString kPadrao = QStringLiteral("_padrao");

QJsonObject migrar(const QJsonObject &dados);

int contar(const QJsonObject &dados, const QString &sala, const QString &comando);

// Não repete um código que já está na lista daquele comando.
QJsonObject adicionar(const QJsonObject &dados, const QString &sala,
                      const QString &comando, const QString &codigo);

QJsonObject apagarUltimo(const QJsonObject &dados, const QString &sala, const QString &comando);

QJsonObject apagarSala(const QJsonObject &dados, const QString &sala);

// Os códigos que a sala usa: os do padrão, trocados pelos da própria sala
// quando ela tem algum para o comando. Comandos sem código ficam de fora.
QJsonObject codigosDaSala(const QJsonObject &dados, const QString &sala);

} // namespace CodigosIR

#endif // CODIGOSIR_H
