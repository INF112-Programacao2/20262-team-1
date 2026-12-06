#include "ProfissionalSaude.h"
#include "Atendimento.h"
#include "Especialidade.h"

#include <algorithm>
#include <iostream>

constexpr const char* CARGO_PROFISSIONAL = "Profissional de saude";

ProfissionalSaude::ProfissionalSaude(int id, const std::string& nome, const std::string& cpf,
                                     int idade, const std::string& matricula,
                                     const std::string& registro, Especialidade* especialidade)
    : Funcionario(id, nome, cpf, idade, matricula),
      m_registro(registro),
      m_especialidadeId(-1),
      m_especialidadeNome("") {
    setEspecialidade(especialidade);
}

std::string ProfissionalSaude::getCargo() const {
    return CARGO_PROFISSIONAL;
}

void ProfissionalSaude::visualizarDados() const {
    Funcionario::visualizarDados();
    std::cout << "   Registro: " << m_registro;
    if (temEspecialidade()) {
        std::cout << " | Especialidade: " << m_especialidadeNome;
    }
    std::cout << "\n";
}

// adicionarProfissional ja ignora repetido, entao chamar duas vezes nao duplica na equipe
// Atendimento finalizado nao recebe mais ninguem na equipe
bool ProfissionalSaude::realizarAtendimento(Atendimento* atendimento) {
    if (atendimento == nullptr) {
        return false;
    }
    if (atendimento->getStatus() == StatusAtendimento::FINALIZADO) {
        return false;
    }
    atendimento->adicionarProfissional(this);
    atendimento->inicializar();
    return true;
}

// Quem nao esta na equipe do atendimento nao pode finalizar ele
// O finalizar do atendimento ja recusa quando ainda tem procedimento pendente
bool ProfissionalSaude::finalizarAtendimento(Atendimento* atendimento) {
    if (atendimento == nullptr) {
        return false;
    }
    const std::vector<ProfissionalSaude*>& equipe = atendimento->getEquipeResponsavel();
    if (std::find(equipe.begin(), equipe.end(), this) == equipe.end()) {
        return false;
    }
    return atendimento->finalizar();
}

//GETTERS
std::string ProfissionalSaude::getRegistro() const {
    return m_registro;
}

bool ProfissionalSaude::temEspecialidade() const {
    return m_especialidadeId != -1;
}

int ProfissionalSaude::getEspecialidadeId() const {
    return m_especialidadeId;
}

std::string ProfissionalSaude::getEspecialidadeNome() const {
    return m_especialidadeNome;
}

//SETTERS
void ProfissionalSaude::setEspecialidade(Especialidade* especialidade) {
    if (especialidade == nullptr) {
        m_especialidadeId = -1;
        m_especialidadeNome = "";
        return;
    }
    m_especialidadeId = especialidade->getId();
    m_especialidadeNome = especialidade->getNome();
}