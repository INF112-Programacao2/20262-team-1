#ifndef RECURSOHOSPITALAR_H
#define RECURSOHOSPITALAR_H

#include <string>

class RecursoHospitalar {
protected:
    int m_id;
    std::string m_nome;
    std::string m_descricao;

public:
    RecursoHospitalar(int id, std::string nome, std::string descricao);
    virtual ~RecursoHospitalar();

    int getId() const;
    std::string getNome() const;
    std::string getDescricao() const;
};
#endif // RECURSOHOSPITALAR_H
