#ifndef SETOR_H
#define SETOR_H

#include <string>
#include <vector>

class Leito;
class RecursoHospitalar;
class Especialidade;

enum class NivelComplexidade {
    BAIXA = 1,  // Ambulatorio, Clinica Medica, casos leves (Prioridade 1 e 2)
    MEDIA = 2,  // Pronto-Socorro, Enfermaria, urgencias (Prioridade 3 e 4)
    ALTA  = 3   // UTI, Terapia Intensiva, emergencias criticas (Prioridade 4 e 5)
};

class Setor {
private:
    int m_id;
    std::string m_nome;
    std::string m_descricao;
    std::vector<Leito*> m_leitos;
    std::vector<RecursoHospitalar*> m_recursos;
    std::vector<Especialidade*> m_especialidades;
    int m_capacidadeMaxima;
    NivelComplexidade m_complexidade;

public:
    ~Setor();
    Setor(int id, std::string nome, std::string descricao, NivelComplexidade complexidade = NivelComplexidade::MEDIA);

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


    NivelComplexidade getComplexidade() const;
    void setComplexidade(NivelComplexidade complexidade);
    int getId() const;
    std::string getNome() const;
    std::string getDescricao() const;
    int getCapacidade() const;
    const std::vector<Leito*>& getLeitos() const;
    const std::vector<Especialidade*>& getEspecialidades() const;
};
#endif // SETOR_H
