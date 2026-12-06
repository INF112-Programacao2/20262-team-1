#ifndef PROFISSIONALSAUDE_H
#define PROFISSIONALSAUDE_H

#include <string>

#include "Funcionario.h"

class Atendimento;
class Especialidade;

// Medico ou enfermeiro, quem realmente atende o paciente
class ProfissionalSaude : public Funcionario {
private:
    std::string m_registro;               // CRM ou COREN

    // guarda so o id e o nome (copia), porque a especialidade pertence ao Setor e ele pode apagar
    int m_especialidadeId;                // -1 se nao tem especialidade
    std::string m_especialidadeNome;

public:
    ProfissionalSaude(int id, const std::string& nome, const std::string& cpf, int idade,
                      const std::string& matricula, const std::string& registro,
                      Especialidade* especialidade);

    std::string getCargo() const override;
    void visualizarDados() const override;

    // Entra na equipe do atendimento e coloca ele em andamento
    // Retorna false se o atendimento for nulo ou ja estiver finalizado
    bool realizarAtendimento(Atendimento* atendimento);

    // Finaliza o atendimento, so quem faz parte da equipe pode finalizar
    // Retorna false se for nulo, se ele nao for da equipe ou se ainda tiver pendencias
    bool finalizarAtendimento(Atendimento* atendimento);

    std::string getRegistro() const;
    bool temEspecialidade() const;
    int getEspecialidadeId() const;
    std::string getEspecialidadeNome() const;
    void setEspecialidade(Especialidade* especialidade);   // copia id e nome, nullptr limpa
};

#endif