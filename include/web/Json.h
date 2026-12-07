#ifndef JSON_H
#define JSON_H

#include <map>
#include <stdexcept>
#include <string>
#include <vector>


class Json {
public:
    enum class Tipo { NULO, BOOLEANO, NUMERO, TEXTO, LISTA, OBJETO };

private:
    Tipo m_tipo;
    bool m_booleano;
    double m_numero;
    std::string m_texto;
    std::vector<Json> m_lista;
    std::map<std::string, Json> m_objeto;

public:
    Json();                              ///< nulo
    Json(bool valor);
    Json(int valor);
    Json(double valor);
    Json(const char* valor);
    Json(const std::string& valor);

    static Json lista();
    static Json objeto();

    /// Lê um texto JSON. Lança std::invalid_argument se o texto for inválido.
    static Json ler(const std::string& texto);

    /// Converte para texto JSON compacto
    std::string serializar() const;

    Tipo getTipo() const;
    bool ehNulo() const;

    // Montagem
    Json& adicionar(const Json& valor);                          ///< para listas
    Json& definir(const std::string& chave, const Json& valor);  ///< para objetos

    // Leitura
    bool contem(const std::string& chave) const;
    const Json& operator[](const std::string& chave) const;      ///< nulo se não existir
    const std::vector<Json>& itens() const;

    // Leitura com conversão e valor padrão (o padrão é usado se faltar o campo)
    std::string texto(const std::string& chave, const std::string& padrao = "") const;
    int inteiro(const std::string& chave, int padrao = 0) const;
    double numero(const std::string& chave, double padrao = 0.0) const;
    bool booleano(const std::string& chave, bool padrao = false) const;

    std::string comoTexto() const;
    double comoNumero() const;
};

#endif
