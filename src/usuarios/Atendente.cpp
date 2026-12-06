#include "Atendente.h"
#include "Atendimento.h"
#include "FilaAtendimento.h"
#include "Paciente.h"
#include "ServicoNotificacao.h"

constexpr const char* CARGO_ATENDENTE = "Atendente";

Atendente::Atendente(int id, const std::string& nome, const std::string& cpf, int idade,
                     const std::string& matricula)
    : Funcionario(id, nome, cpf, idade, matricula) {}

std::string Atendente::getCargo() const {
    return CARGO_ATENDENTE;
}

// A fila ja reorganiza por prioridade ao adicionar
// O paciente tambem guarda o atendimento no historico (se ja tinha, nao duplica)
bool Atendente::encaminharParaFila(Atendimento* atendimento, FilaAtendimento* fila,
                                   ServicoNotificacao* notificacao) {
    if (atendimento == nullptr || fila == nullptr) {
        return false;
    }
    if (!fila->adicionarAtendimento(atendimento)) {
        return false;
    }
    atendimento->setFila(fila);

    Paciente* paciente = atendimento->getPaciente();
    if (paciente != nullptr) {
        paciente->adicionarAtendimento(atendimento);
        if (notificacao != nullptr) {
            notificacao->enviarNotificacao(paciente, "Voce entrou na fila de atendimento.");
        }
    }
    return true;
}

// Quem sai da fila ja passa para em atendimento
Atendimento* Atendente::chamarProximo(FilaAtendimento* fila, ServicoNotificacao* notificacao) {
    if (fila == nullptr) {
        return nullptr;
    }
    Atendimento* proximo = fila->chamarProximo();
    if (proximo != nullptr) {
        proximo->setFila(nullptr);
        proximo->inicializar();
        if (notificacao != nullptr) {
            notificacao->chamarPaciente(proximo->getPaciente());
        }
    }
    return proximo;
}