
#ifndef REPOSITORIO_H
#define REPOSITORIO_H

#include <sqlite3.h>
#include <cstddef>
#include <string>
#include <optional>
#include <vector>
#include <variant>

#include "Setor.h"

enum class Entidade {
    Paciente, Acompanhante, Atendente, Administrador, ProfissionalSaude,
    Medico, Enfermeiro, Especialidade, Hospital, Setor, SetorEspecialidade,
    Leito, Atendimento, AtendimentoProfissional, Procedimento,
    RecursoHospitalar, Equipamento, Material, SetorRecurso, Medicamento,
    ReceitaMedica, ItemReceita, FilaAtendimento, ItemFila
};

struct FiltrosBusca {
    std::optional<int> id;
    std::optional<std::string> nome;
    std::optional<std::string> cpf;
    std::optional<std::string> login;
    std::optional<std::string> registro;
    std::optional<std::string> status;
    std::optional<std::string> data;
    std::optional<int> prioridade;
    std::optional<int> setorId;
    std::optional<int> pacienteId;
    std::optional<int> profissionalId;
    std::optional<int> especialidadeId;
    std::optional<int> hospitalId;
    std::optional<int> atendimentoId;
    std::optional<int> recursoId;
    std::optional<int> medicamentoId;
    std::optional<int> receitaId;
    std::optional<int> medicoId;
    std::optional<int> filaId;
    std::optional<bool> ativo;
    std::optional<bool> executado;
    std::optional<bool> emitida;
};

class Repositorio {
public:
    using Parametro = std::variant<int, double, std::string, bool, std::nullptr_t>;
    using LinhaConsulta = std::vector<std::optional<std::string>>;
    using ResultadoConsulta = std::vector<LinhaConsulta>;

private:
    sqlite3* m_conexao;
    std::string m_caminhoArquivoBD;

    bool conectar();
    void desconectar();
    bool criarTabelas();

    bool executarComando(const std::string& sql,
                         const std::vector<Parametro>& parametros);
    int executarInsert(const std::string& sql,
                       const std::vector<Parametro>& parametros);
    bool existe(const std::string& sql,
                const std::vector<Parametro>& parametros);
    std::vector<int> buscarIds(const std::string& sql,
                               const std::vector<Parametro>& parametros);

public:
    Repositorio(const std::string& caminho);
    ~Repositorio();

    bool executarSQL(const std::string& sql);
    // nullopt indica erro; resultado presente vazio indica consulta sem linhas.
    std::optional<ResultadoConsulta> consultar(
        const std::string& sql,
        const std::vector<Parametro>& parametros = {});

    // CRUD com parâmetros explícitos
    int cadastrarPaciente(const std::string& nome, const std::string& cpf,
        const std::string& dataNascimento, int idade, const std::string& telefone,
        const std::string& email, const std::string& login,
        const std::string& senhaHash, bool ativo, int prioridade);
    bool atualizarPaciente(int id, const std::string& nome, const std::string& cpf,
        const std::string& dataNascimento, int idade, const std::string& telefone,
        const std::string& email, const std::string& login,
        const std::string& senhaHash, bool ativo, int prioridade);
    bool removerPaciente(int id);

    int cadastrarAcompanhante(const std::string& nome, const std::string& cpf,
        const std::string& dataNascimento, int idade, const std::string& telefone,
        const std::string& email, const std::string& login,
        const std::string& senhaHash, bool ativo, const std::string& parentesco,
        std::optional<int> pacienteId, bool autorizado);
    bool atualizarAcompanhante(int id, const std::string& nome,
        const std::string& cpf, const std::string& dataNascimento, int idade,
        const std::string& telefone, const std::string& email,
        const std::string& login, const std::string& senhaHash, bool ativo,
        const std::string& parentesco, std::optional<int> pacienteId, bool autorizado);
    bool removerAcompanhante(int id);

    int cadastrarAtendente(const std::string& nome, const std::string& cpf,
        const std::string& dataNascimento, int idade, const std::string& telefone,
        const std::string& email, const std::string& login,
        const std::string& senhaHash, bool ativo, const std::string& escala,
        std::optional<int> setorId);
    bool atualizarAtendente(int id, const std::string& nome,
        const std::string& cpf, const std::string& dataNascimento, int idade,
        const std::string& telefone, const std::string& email,
        const std::string& login, const std::string& senhaHash,
        bool ativo, const std::string& escala, std::optional<int> setorId);
    bool removerAtendente(int id);

    int cadastrarAdministrador(const std::string& nome, const std::string& cpf,
        const std::string& dataNascimento, int idade, const std::string& telefone,
        const std::string& email, const std::string& login,
        const std::string& senhaHash, bool ativo, const std::string& escala,
        std::optional<int> setorId);
    bool atualizarAdministrador(int id, const std::string& nome,
        const std::string& cpf, const std::string& dataNascimento, int idade,
        const std::string& telefone, const std::string& email,
        const std::string& login, const std::string& senhaHash,
        bool ativo, const std::string& escala, std::optional<int> setorId);
    bool removerAdministrador(int id);

    int cadastrarProfissionalSaude(const std::string& nome, const std::string& cpf,
        const std::string& dataNascimento, int idade, const std::string& telefone,
        const std::string& email, const std::string& login,
        const std::string& senhaHash, bool ativo, const std::string& escala,
        const std::string& registroProfissional, std::optional<int> especialidadeId,
        std::optional<int> setorId);
    bool atualizarProfissionalSaude(int id, const std::string& nome,
        const std::string& cpf, const std::string& dataNascimento, int idade,
        const std::string& telefone, const std::string& email,
        const std::string& login, const std::string& senhaHash, bool ativo,
        const std::string& escala, const std::string& registroProfissional,
        std::optional<int> especialidadeId, std::optional<int> setorId);
    bool removerProfissionalSaude(int id);
    int cadastrarMedicoCompleto(const std::string& nome, const std::string& cpf,
        const std::string& dataNascimento, int idade, const std::string& telefone,
        const std::string& email, const std::string& login,
        const std::string& senhaHash, bool ativo, const std::string& escala,
        const std::string& registroProfissional,
        std::optional<int> especialidadeId, std::optional<int> setorId);
    int cadastrarEnfermeiroCompleto(const std::string& nome,
        const std::string& cpf, const std::string& dataNascimento, int idade,
        const std::string& telefone, const std::string& email,
        const std::string& login, const std::string& senhaHash, bool ativo,
        const std::string& escala, const std::string& registroProfissional,
        std::optional<int> especialidadeId, std::optional<int> setorId);
    bool cadastrarMedico(int profissionalId);
    bool removerMedico(int profissionalId);
    bool cadastrarEnfermeiro(int profissionalId);
    bool removerEnfermeiro(int profissionalId);

    int cadastrarEspecialidade(const std::string& nome, const std::string& descricao);
    bool atualizarEspecialidade(int id, const std::string& nome,
                                const std::string& descricao);
    bool removerEspecialidade(int id);

    int cadastrarHospital(const std::string& nome, const std::string& endereco);
    bool atualizarHospital(int id, const std::string& nome,
                           const std::string& endereco);
    bool removerHospital(int id);

    int cadastrarSetor(const std::string& nome, const std::string& descricao,
                       NivelComplexidade complexidade, int capacidadeMaxima,
                       int hospitalId);
    bool atualizarSetor(int id, const std::string& nome,
        const std::string& descricao, NivelComplexidade complexidade,
        int capacidadeMaxima, int hospitalId);
    bool removerSetor(int id);

    bool cadastrarSetorEspecialidade(int setorId, int especialidadeId);
    bool removerSetorEspecialidade(int setorId, int especialidadeId);

    int cadastrarLeito(const std::string& status, std::optional<int> pacienteId,
                       int setorId);
    bool atualizarLeito(int id, const std::string& status,
        std::optional<int> pacienteId, int setorId);
    bool removerLeito(int id);

    int cadastrarAtendimento(const std::string& data, const std::string& status,
        int prioridade, double tempoEstimadoMin, int pacienteId, int setorId);
    bool atualizarAtendimento(int id, const std::string& data,
        const std::string& status, int prioridade, double tempoEstimadoMin,
        int pacienteId, int setorId);
    bool removerAtendimento(int id);

    bool cadastrarAtendimentoProfissional(int atendimentoId, int profissionalId);
    bool removerAtendimentoProfissional(int atendimentoId, int profissionalId);

    int cadastrarProcedimento(const std::string& nome, const std::string& descricao,
        const std::string& tipo, double duracaoMin, const std::string& data,
        bool executado, int atendimentoId, std::optional<int> profissionalId);
    bool atualizarProcedimento(int id, const std::string& nome,
        const std::string& descricao, const std::string& tipo,
        double duracaoMin, const std::string& data, bool executado,
        int atendimentoId, std::optional<int> profissionalId);
    bool removerProcedimento(int id);

    int cadastrarRecursoHospitalar(const std::string& nome,
                                   const std::string& descricao);
    bool atualizarRecursoHospitalar(int id, const std::string& nome,
                                    const std::string& descricao);
    bool removerRecursoHospitalar(int id);

    bool cadastrarEquipamento(int recursoId, const std::string& status);
    bool atualizarEquipamento(int recursoId, const std::string& status);
    bool removerEquipamento(int recursoId);

    bool cadastrarMaterial(int recursoId, const std::string& unidadeMedida,
                           double quantidade);
    bool atualizarMaterial(int recursoId, const std::string& unidadeMedida,
                           double quantidade);
    bool removerMaterial(int recursoId);

    bool cadastrarSetorRecurso(int setorId, int recursoId);
    bool removerSetorRecurso(int setorId, int recursoId);

    int cadastrarMedicamento(const std::string& nome, const std::string& descricao);
    bool atualizarMedicamento(int id, const std::string& nome,
                              const std::string& descricao);
    bool removerMedicamento(int id);

    int cadastrarReceitaMedica(const std::string& data,
        const std::string& observacoes, bool emitida, int pacienteId,
        int medicoId, std::optional<int> atendimentoId);
    bool atualizarReceitaMedica(int id, const std::string& data,
        const std::string& observacoes, bool emitida, int pacienteId,
        int medicoId, std::optional<int> atendimentoId);
    bool removerReceitaMedica(int id);

    int cadastrarItemReceita(const std::string& dosagem, int quantidade,
        const std::string& descricaoUso, int receitaId, int medicamentoId);
    bool atualizarItemReceita(int id, const std::string& dosagem,
        int quantidade, const std::string& descricaoUso,
        int receitaId, int medicamentoId);
    bool removerItemReceita(int id);

    int cadastrarFilaAtendimento(int setorId);
    bool atualizarFilaAtendimento(int filaId, int setorId);
    bool removerFilaAtendimento(int filaId);

    bool cadastrarItemFila(int filaId, int atendimentoId, int posicao);
    bool atualizarItemFila(int filaId, int atendimentoId, int novaPosicao);
    bool removerItemFila(int filaId, int atendimentoId);

    // Busca reduzida: IDs das entidades que satisfazem os filtros opcionais.
    std::vector<int> buscar(Entidade entidade, const FiltrosBusca& filtros = {});
    bool verificarRelacionamento(Entidade entidade, int primeiroId,
                                 int segundoId);
};

#endif
