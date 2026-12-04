#ifndef SETOR_H
#define SETOR_H

#include <string>
#include <vector>

class Leito;
class RecursoHospitalar;
class Especialidade;

class Setor {
private:
    int m_id;
    std::string m_nome;
    std::string m_descricao;
    std::vector<Leito*> m_leitos;
    std::vector<RecursoHospitalar*> m_recursos;
    std::vector<Especialidade*> m_especialidades;
    int m_capacidadeMaxima;

public:
    ~Setor();
    Setor(int id, std::string nome, std::string descricao);

    void adicionarLeito(Leito* l);
    void removerLeito(Leito* l);
    Leito* buscarLeito(int id) const;

    void adicionarRecurso(RecursoHospitalar* r);
    void removerRecurso(RecursoHospitalar* r);
    RecursoHospitalar* buscarRecurso(int id) const;

    void adicionarEspecialidade(Especialidade* e);
    void removerEspecialidade(Especialidade* e);
    Especialidade* buscarEspecialidade(int id) const;

    int calcularLotacao() const;
    std::vector<Leito*> consultarLeitosDisponiveis() const;
    std::vector<RecursoHospitalar*> consultarRecursos() const;
    
    int getId() const;
    std::string getNome() const;
    std::string getDescricao() const;
    int getCapacidade() const;
    const std::vector<Leito*>& getLeitos() const;
    const std::vector<Especialidade*>& getEspecialidades() const;
};
#endif // SETOR_H
