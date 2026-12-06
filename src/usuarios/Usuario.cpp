#include "Usuario.h"

#include <stdexcept>

Usuario::Usuario(int id, const std::string& nome, const std::string& cpf, int idade)
    : m_id(id),
      m_nome(nome),
      m_cpf(cpf),
      m_idade(idade) {
    // Se algum dado nao fizer sentido o objeto nem chega a ser criado
    if (nome.empty()) {
        throw std::invalid_argument("Nome do usuario nao pode ser vazio.");
    }
    if (cpf.empty()) {
        throw std::invalid_argument("CPF do usuario nao pode ser vazio.");
    }
    if (idade < 0) {
        throw std::invalid_argument("Idade do usuario nao pode ser negativa.");
    }
}

// Destrutor virtual para apagar certo quando o objeto e guardado como Usuario*
Usuario::~Usuario() = default;

//GETTERS
int Usuario::getId() const {
    return m_id;
}

std::string Usuario::getNome() const {
    return m_nome;
}

std::string Usuario::getCpf() const {
    return m_cpf;
}

int Usuario::getIdade() const {
    return m_idade;
}

//SETTERS
void Usuario::setNome(const std::string& nome) {
    if (nome.empty()) {
        throw std::invalid_argument("Nome do usuario nao pode ser vazio.");
    }
    m_nome = nome;
}

// Antes a idade negativa era ignorada em silencio, agora avisa que o valor esta errado
void Usuario::setIdade(int idade) {
    if (idade < 0) {
        throw std::invalid_argument("Idade do usuario nao pode ser negativa.");
    }
    m_idade = idade;
}