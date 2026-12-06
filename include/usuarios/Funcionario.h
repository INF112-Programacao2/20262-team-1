#ifndef FUNCIONARIO_H
#define FUNCIONARIO_H

#include <string>

#include "Usuario.h"

class Setor;

// Base de quem trabalha no hospital. Continua abstrata porque cada cargo diz o seu nome
class Funcionario : public Usuario {
private:
    std::string m_matricula;
        // guarda so o id e o nome do setor (copia), porque quem apaga o Setor e o Hospital
    int m_setorId;               // -1 se ainda nao foi alocado em nenhum setor
    std::string m_setorNome; 

public:
    Funcionario(int id, const std::string& nome, const std::string& cpf, int idade,
                const std::string& matricula);

    virtual std::string getCargo() const = 0;
    void visualizarDados() const override;

    std::string getMatricula() const;
        bool temSetor() const;
    int getSetorId() const;
    std::string getSetorNome() const;
    void setSetor(Setor* setor); // copia id e nome, nullptr tira do setor
};

#endif
