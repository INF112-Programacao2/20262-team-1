#include "../include/RecursoHospitalar.h"

RecursoHospitalar::RecursoHospitalar(int id, std::string nome, std::string descricao) {
    m_id = id;
    m_nome = nome;
    m_descricao = descricao;
}

RecursoHospitalar::~RecursoHospitalar()=default;

int RecursoHospitalar::getId() const {
    return m_id;
}

std::string RecursoHospitalar::getNome() const {
    return m_nome;
}

std::string RecursoHospitalar::getDescricao() const {
    return m_descricao;
}
