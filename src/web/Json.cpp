#include "Json.h"

#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <sstream>

namespace {

// Lê o texto caractere a caractere (analisador descendente recursivo)
class LeitorJson {
private:
    const std::string& m_texto;
    size_t m_pos;

    void pularEspacos() {
        while (m_pos < m_texto.size() &&
               (m_texto[m_pos] == ' ' || m_texto[m_pos] == '\n' ||
                m_texto[m_pos] == '\r' || m_texto[m_pos] == '\t')) {
            m_pos++;
        }
    }

    char atual() const {
        if (m_pos >= m_texto.size()) {
            throw std::invalid_argument("JSON terminou antes do esperado");
        }
        return m_texto[m_pos];
    }

    void esperar(char c) {
        if (atual() != c) {
            throw std::invalid_argument(std::string("JSON invalido: esperado '") + c + "'");
        }
        m_pos++;
    }

    bool consumirPalavra(const std::string& palavra) {
        if (m_texto.compare(m_pos, palavra.size(), palavra) == 0) {
            m_pos += palavra.size();
            return true;
        }
        return false;
    }

    // Converte um código \uXXXX para UTF-8
    static void anexarUtf8(std::string& saida, unsigned int codigo) {
        if (codigo < 0x80) {
            saida += static_cast<char>(codigo);
        } else if (codigo < 0x800) {
            saida += static_cast<char>(0xC0 | (codigo >> 6));
            saida += static_cast<char>(0x80 | (codigo & 0x3F));
        } else {
            saida += static_cast<char>(0xE0 | (codigo >> 12));
            saida += static_cast<char>(0x80 | ((codigo >> 6) & 0x3F));
            saida += static_cast<char>(0x80 | (codigo & 0x3F));
        }
    }

    std::string lerTexto() {
        esperar('"');
        std::string resultado;
        while (atual() != '"') {
            char c = m_texto[m_pos++];
            if (c != '\\') {
                resultado += c;
                continue;
            }
            char escape = atual();
            m_pos++;
            switch (escape) {
                case '"':  resultado += '"';  break;
                case '\\': resultado += '\\'; break;
                case '/':  resultado += '/';  break;
                case 'n':  resultado += '\n'; break;
                case 't':  resultado += '\t'; break;
                case 'r':  resultado += '\r'; break;
                case 'b':  resultado += '\b'; break;
                case 'f':  resultado += '\f'; break;
                case 'u': {
                    if (m_pos + 4 > m_texto.size()) {
                        throw std::invalid_argument("JSON invalido: escape \\u incompleto");
                    }
                    unsigned int codigo = static_cast<unsigned int>(
                        std::strtoul(m_texto.substr(m_pos, 4).c_str(), nullptr, 16));
                    m_pos += 4;
                    anexarUtf8(resultado, codigo);
                    break;
                }
                default:
                    throw std::invalid_argument("JSON invalido: escape desconhecido");
            }
        }
        m_pos++;   // fecha aspas
        return resultado;
    }

    Json lerNumero() {
        size_t inicio = m_pos;
        while (m_pos < m_texto.size() &&
               (std::isdigit(static_cast<unsigned char>(m_texto[m_pos])) ||
                m_texto[m_pos] == '-' || m_texto[m_pos] == '+' ||
                m_texto[m_pos] == '.' || m_texto[m_pos] == 'e' || m_texto[m_pos] == 'E')) {
            m_pos++;
        }
        std::string trecho = m_texto.substr(inicio, m_pos - inicio);
        char* fim = nullptr;
        double valor = std::strtod(trecho.c_str(), &fim);
        if (trecho.empty() || fim == nullptr || *fim != '\0') {
            throw std::invalid_argument("JSON invalido: numero mal formado");
        }
        return Json(valor);
    }

    Json lerLista() {
        esperar('[');
        Json lista = Json::lista();
        pularEspacos();
        if (atual() == ']') {
            m_pos++;
            return lista;
        }
        while (true) {
            lista.adicionar(lerValor());
            pularEspacos();
            if (atual() == ',') {
                m_pos++;
                continue;
            }
            esperar(']');
            return lista;
        }
    }

    Json lerObjeto() {
        esperar('{');
        Json objeto = Json::objeto();
        pularEspacos();
        if (atual() == '}') {
            m_pos++;
            return objeto;
        }
        while (true) {
            pularEspacos();
            std::string chave = lerTexto();
            pularEspacos();
            esperar(':');
            objeto.definir(chave, lerValor());
            pularEspacos();
            if (atual() == ',') {
                m_pos++;
                continue;
            }
            esperar('}');
            return objeto;
        }
    }

public:
    explicit LeitorJson(const std::string& texto) : m_texto(texto), m_pos(0) {}

    Json lerValor() {
        pularEspacos();
        char c = atual();
        if (c == '{') return lerObjeto();
        if (c == '[') return lerLista();
        if (c == '"') return Json(lerTexto());
        if (consumirPalavra("true")) return Json(true);
        if (consumirPalavra("false")) return Json(false);
        if (consumirPalavra("null")) return Json();
        return lerNumero();
    }

    void verificarFim() {
        pularEspacos();
        if (m_pos != m_texto.size()) {
            throw std::invalid_argument("JSON invalido: conteudo extra no final");
        }
    }
};

std::string escaparTexto(const std::string& texto) {
    std::string saida = "\"";
    for (unsigned char c : texto) {
        switch (c) {
            case '"':  saida += "\\\""; break;
            case '\\': saida += "\\\\"; break;
            case '\n': saida += "\\n";  break;
            case '\r': saida += "\\r";  break;
            case '\t': saida += "\\t";  break;
            default:
                if (c < 0x20) {
                    char buffer[8];
                    std::snprintf(buffer, sizeof(buffer), "\\u%04x", c);
                    saida += buffer;
                } else {
                    saida += static_cast<char>(c);
                }
        }
    }
    return saida + "\"";
}

const Json JSON_NULO;

} // namespace


Json::Json() : m_tipo(Tipo::NULO), m_booleano(false), m_numero(0.0) {}
Json::Json(bool valor) : m_tipo(Tipo::BOOLEANO), m_booleano(valor), m_numero(0.0) {}
Json::Json(int valor) : m_tipo(Tipo::NUMERO), m_booleano(false), m_numero(valor) {}
Json::Json(double valor) : m_tipo(Tipo::NUMERO), m_booleano(false), m_numero(valor) {}
Json::Json(const char* valor) : m_tipo(Tipo::TEXTO), m_booleano(false), m_numero(0.0), m_texto(valor) {}
Json::Json(const std::string& valor) : m_tipo(Tipo::TEXTO), m_booleano(false), m_numero(0.0), m_texto(valor) {}

Json Json::lista() {
    Json j;
    j.m_tipo = Tipo::LISTA;
    return j;
}

Json Json::objeto() {
    Json j;
    j.m_tipo = Tipo::OBJETO;
    return j;
}

Json Json::ler(const std::string& texto) {
    LeitorJson leitor(texto);
    Json resultado = leitor.lerValor();
    leitor.verificarFim();
    return resultado;
}

std::string Json::serializar() const {
    switch (m_tipo) {
        case Tipo::NULO:
            return "null";
        case Tipo::BOOLEANO:
            return m_booleano ? "true" : "false";
        case Tipo::NUMERO: {
            if (std::isfinite(m_numero) && m_numero == std::floor(m_numero) &&
                std::fabs(m_numero) < 1e15) {
                return std::to_string(static_cast<long long>(m_numero));
            }
            std::ostringstream oss;
            oss << m_numero;
            return oss.str();
        }
        case Tipo::TEXTO:
            return escaparTexto(m_texto);
        case Tipo::LISTA: {
            std::string saida = "[";
            for (size_t i = 0; i < m_lista.size(); i++) {
                if (i > 0) saida += ",";
                saida += m_lista[i].serializar();
            }
            return saida + "]";
        }
        case Tipo::OBJETO: {
            std::string saida = "{";
            bool primeiro = true;
            for (const auto& par : m_objeto) {
                if (!primeiro) saida += ",";
                primeiro = false;
                saida += escaparTexto(par.first) + ":" + par.second.serializar();
            }
            return saida + "}";
        }
    }
    return "null";
}

Json::Tipo Json::getTipo() const {
    return m_tipo;
}

bool Json::ehNulo() const {
    return m_tipo == Tipo::NULO;
}

Json& Json::adicionar(const Json& valor) {
    m_tipo = Tipo::LISTA;
    m_lista.push_back(valor);
    return *this;
}

Json& Json::definir(const std::string& chave, const Json& valor) {
    m_tipo = Tipo::OBJETO;
    m_objeto[chave] = valor;
    return *this;
}

bool Json::contem(const std::string& chave) const {
    return m_tipo == Tipo::OBJETO && m_objeto.count(chave) > 0;
}

const Json& Json::operator[](const std::string& chave) const {
    if (m_tipo != Tipo::OBJETO) {
        return JSON_NULO;
    }
    auto it = m_objeto.find(chave);
    return it == m_objeto.end() ? JSON_NULO : it->second;
}

const std::vector<Json>& Json::itens() const {
    return m_lista;
}

std::string Json::texto(const std::string& chave, const std::string& padrao) const {
    const Json& valor = (*this)[chave];
    if (valor.m_tipo == Tipo::TEXTO) return valor.m_texto;
    if (valor.m_tipo == Tipo::NUMERO) return valor.serializar();
    return padrao;
}

int Json::inteiro(const std::string& chave, int padrao) const {
    const Json& valor = (*this)[chave];
    if (valor.m_tipo == Tipo::NUMERO) return static_cast<int>(valor.m_numero);
    if (valor.m_tipo == Tipo::TEXTO && !valor.m_texto.empty()) {
        char* fim = nullptr;
        long convertido = std::strtol(valor.m_texto.c_str(), &fim, 10);
        if (fim != nullptr && *fim == '\0') return static_cast<int>(convertido);
    }
    return padrao;
}

double Json::numero(const std::string& chave, double padrao) const {
    const Json& valor = (*this)[chave];
    if (valor.m_tipo == Tipo::NUMERO) return valor.m_numero;
    if (valor.m_tipo == Tipo::TEXTO && !valor.m_texto.empty()) {
        char* fim = nullptr;
        double convertido = std::strtod(valor.m_texto.c_str(), &fim);
        if (fim != nullptr && *fim == '\0') return convertido;
    }
    return padrao;
}

bool Json::booleano(const std::string& chave, bool padrao) const {
    const Json& valor = (*this)[chave];
    return valor.m_tipo == Tipo::BOOLEANO ? valor.m_booleano : padrao;
}

std::string Json::comoTexto() const {
    return m_tipo == Tipo::TEXTO ? m_texto : serializar();
}

double Json::comoNumero() const {
    return m_tipo == Tipo::NUMERO ? m_numero : 0.0;
}
