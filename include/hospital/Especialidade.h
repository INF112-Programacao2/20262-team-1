#ifndef ESPECIALIDADE_H
#define ESPECIALIDADE_H

#include <string>

class Especialidade {
private:
    int m_id;
    std::string m_nome;
    std::string m_descricao;

public:
    Especialidade(int id, std::string nome, std::string descricao);
    ~Especialidade();
    
    int getId() const;
    std::string getNome() const;
    std::string getDescricao() const;
};
#endif // ESPECIALIDADE_H
