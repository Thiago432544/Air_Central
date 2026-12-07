#include "codigosir.h"

#include <QJsonArray>

namespace CodigosIR {

// Formato antigo: os valores do topo são listas de códigos (um conjunto só).
static bool ehFormatoAntigo(const QJsonObject &dados)
{
    for (auto it = dados.begin(); it != dados.end(); ++it) {
        if (it.value().isArray())
            return true;
    }
    return false;
}

QJsonObject migrar(const QJsonObject &dados)
{
    if (!ehFormatoAntigo(dados))
        return dados;

    QJsonObject novo;
    novo[kPadrao] = dados;
    return novo;
}

int contar(const QJsonObject &dados, const QString &sala, const QString &comando)
{
    return dados.value(sala).toObject().value(comando).toArray().size();
}

QJsonObject adicionar(const QJsonObject &dados, const QString &sala,
                      const QString &comando, const QString &codigo)
{
    QJsonObject daSala = dados.value(sala).toObject();
    QJsonArray lista = daSala.value(comando).toArray();
    if (lista.contains(codigo))
        return dados;

    lista.append(codigo);
    daSala[comando] = lista;

    QJsonObject novo = dados;
    novo[sala] = daSala;
    return novo;
}

QJsonObject apagarUltimo(const QJsonObject &dados, const QString &sala, const QString &comando)
{
    QJsonObject daSala = dados.value(sala).toObject();
    QJsonArray lista = daSala.value(comando).toArray();
    if (lista.isEmpty())
        return dados;

    lista.removeLast();
    daSala[comando] = lista;

    QJsonObject novo = dados;
    novo[sala] = daSala;
    return novo;
}

QJsonObject apagarSala(const QJsonObject &dados, const QString &sala)
{
    QJsonObject novo = dados;
    novo.remove(sala);
    return novo;
}

QJsonObject codigosDaSala(const QJsonObject &dados, const QString &sala)
{
    QJsonObject resultado;

    const QJsonObject padrao = dados.value(kPadrao).toObject();
    for (auto it = padrao.begin(); it != padrao.end(); ++it) {
        if (!it.value().toArray().isEmpty())
            resultado[it.key()] = it.value();
    }

    const QJsonObject daSala = dados.value(sala).toObject();
    for (auto it = daSala.begin(); it != daSala.end(); ++it) {
        if (!it.value().toArray().isEmpty())
            resultado[it.key()] = it.value();
    }

    return resultado;
}

} // namespace CodigosIR
