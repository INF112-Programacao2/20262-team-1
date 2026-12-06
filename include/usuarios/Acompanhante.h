#ifndef ACOMPANHANTE_H
#define ACOMPANHANTE_H

#include <string>

#include "Usuario.h"

class Paciente;

// Quem acompanha um paciente durante o atendimento
class Acompanhante : public Usuario {
private:
    std::string m_parentesco;   // ex.: "mae", "filho"
    Paciente* m_paciente;       // nullptr enquanto nao estiver ligado a um paciente
    bool m_autorizado;          // so quem e autorizado pode ver o status do paciente

public:
    Acompanhante(int id, const std::string& nome, const std::string& cpf, int idade,
                 const std::string& parentesco);

    void visualizarDados() const override;

    // Mostra o status do atendimento do paciente que ele acompanha
    // Lanca AcessoNegadoException se ainda nao foi autorizado
    std::string consultarStatusPaciente() const;

    std::string getParentesco() const;
    Paciente* getPaciente() const;
    bool estaAutorizado() const;

    // Quem liga os dois lados e o Paciente::setAcompanhante, entao prefira usar ele
    void setPaciente(Paciente* paciente);
    void setAutorizado(bool autorizado);
};

#endif