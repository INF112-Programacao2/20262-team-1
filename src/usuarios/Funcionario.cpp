#include "Funcionario.h"
#include "Setor.h"

#include <iostream>

Funcionario::Funcionario(int id, const std::string& nome, const std::string& cpf, int idade,
                         const std::string& matricula)
    : Usuario(id, nome, cpf, idade),
      m_matricula(matricula),
      m_setorId(-1), m_setorNome("") {}

// Dados em comum de todo funcionario, as filhas podem acrescentar o resto
void Funcionario::visualizarDados() const {
    std::cout << getCargo() << ": " << getNome()
              << " | Id: " << getId()
              << " | CPF: " << getCpf()
              << " | Idade: " << getIdade()
              << " | Matricula: " << m_matricula;

       if (temSetor()) {
        std::cout << " | Setor: " << m_setorNome;
    }
    std::cout << "\n";
}

//GETTERS
std::string Funcionario::getMatricula() const {
    return m_matricula;
}

bool Funcionario::temSetor() const {
    return m_setorId != -1;
}

int Funcionario::getSetorId() const {
    return m_setorId;
}

std::string Funcionario::getSetorNome() const {
    return m_setorNome;
}


//SETTERS
void Funcionario::setSetor(Setor* setor) {
    if (setor == nullptr) {
        m_setorId = -1;
        m_setorNome = "";
        return;
    }
    m_setorId = setor->getId();
    m_setorNome = setor->getNome();
}
