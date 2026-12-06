#include "Acompanhante.h"
#include "AcessoNegadoException.h"
#include "Paciente.h"
#include "StatusAtendimento.h"

#include <iostream>
#include <stdexcept>

// Transforma o status em texto para mostrar para o acompanhante
static std::string textoDoStatus(StatusAtendimento status) {
    switch (status) {
        case StatusAtendimento::EM_ESPERA:      return "Em espera";
        case StatusAtendimento::EM_ATENDIMENTO: return "Em atendimento";
        case StatusAtendimento::FINALIZADO:     return "Finalizado";
    }
    return "Desconhecido";
}

// Nasce sem paciente e sem autorizacao, quem faz a ligacao e o Paciente::setAcompanhante
Acompanhante::Acompanhante(int id, const std::string& nome, const std::string& cpf, int idade,
                           const std::string& parentesco)
    : Usuario(id, nome, cpf, idade),
      m_parentesco(parentesco),
      m_paciente(nullptr),
      m_autorizado(false) {}

void Acompanhante::visualizarDados() const {
    std::cout << "Acompanhante: " << getNome()
              << " | Id: " << getId()
              << " | CPF: " << getCpf()
              << " | Idade: " << getIdade()
              << " | Parentesco: " << m_parentesco
              << " | Autorizado: " << (m_autorizado ? "SIM" : "NAO") << "\n";
}

// Sem paciente ou sem atendimento nao e erro, so devolve um aviso
// Sem autorizacao ai sim e erro de acesso e lanca excecao
// O Paciente lanca logic_error quando nunca teve atendimento, aqui a gente captura e avisa
std::string Acompanhante::consultarStatusPaciente() const {
    if (m_paciente == nullptr) {
        return "Nenhum paciente vinculado a este acompanhante.";
    }
    if (!m_autorizado) {
        throw AcessoNegadoException("ver o atendimento do paciente (acompanhante nao autorizado)");
    }
    try {
        StatusAtendimento status = m_paciente->consultarStatusAtendimento();
        return "Atendimento de " + m_paciente->getNome() + ": " + textoDoStatus(status);
    } catch (const std::logic_error&) {
        return m_paciente->getNome() + " ainda nao tem atendimento registrado.";
    }
}

//GETTERS
std::string Acompanhante::getParentesco() const {
    return m_parentesco;
}

Paciente* Acompanhante::getPaciente() const {
    return m_paciente;
}

bool Acompanhante::estaAutorizado() const {
    return m_autorizado;
}

//SETTERS
void Acompanhante::setPaciente(Paciente* paciente) {
    m_paciente = paciente;
}

void Acompanhante::setAutorizado(bool autorizado) {
    m_autorizado = autorizado;
}