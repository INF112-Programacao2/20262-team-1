#ifndef SISTEMA_HOSPITALAR_H
#define SISTEMA_HOSPITALAR_H

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include "Acompanhante.h"
#include "Administrador.h"
#include "Atendente.h"
#include "Atendimento.h"
#include "ControleAcesso.h"
#include <stdexcept>
#include "FilaAtendimento.h"
#include "GerenciadorFluxo.h"
#include "Hospital.h"
#include "Medicamento.h"
#include "Paciente.h"
#include "ProfissionalSaude.h"
#include "ReceitaMedica.h"
#include "RegistroAuditoria.h"
#include "Repositorio.h"
#include "Relatorio.h"
#include "ServicoNotificacao.h"
#include "Setor.h"
#include "StatusEquipamento.h"
#include "StatusLeito.h"

class Setor;
class Leito;
class RecursoHospitalar;
class Especialidade;

/**
 * @file SistemaHospitalar.h
 * @brief Fachada que reúne todas as classes do domínio.
 *
 * É o único ponto de entrada usado pela interface web (e que pode ser usado pelo
 * modo em lote). Ela é dona de todos os objetos (pacientes, funcionários,
 * atendimentos, filas...), aplica as permissões do ControleAcesso e registra
 * cada decisão na auditoria.
 *
 * Toda operação que altera dados recebe o usuário que está fazendo a ação.
 * Erros são lançados como exceções (std::invalid_argument, std::out_of_range, std::domain_error).
 */

/// Um item da receita, como chega da interface
struct ItemPrescricao {
    int medicamentoId;
    std::string dosagem;
    int quantidade;
    std::string descricaoUso;
};

/// Um leito junto com o setor ao qual pertence
struct LocalLeito {
    Setor* setor;
    Leito* leito;
};

/// Um recurso junto com o setor ao qual pertence
struct LocalRecurso {
    Setor* setor;
    RecursoHospitalar* recurso;
};


class SistemaHospitalar {
private:
    std::unique_ptr<Hospital> m_hospital;
    ControleAcesso m_controle;
    GerenciadorFluxo m_fluxo;
    ServicoNotificacao m_notificacoes;
    RegistroAuditoria m_auditoria;
    Relatorio m_relatorio;

    std::vector<std::unique_ptr<Paciente>> m_pacientes;
    std::vector<std::unique_ptr<Acompanhante>> m_acompanhantes;
    std::vector<std::unique_ptr<Funcionario>> m_funcionarios;
    std::vector<std::unique_ptr<Atendimento>> m_atendimentos;
    std::vector<std::unique_ptr<Medicamento>> m_medicamentos;

    std::map<int, std::unique_ptr<FilaAtendimento>> m_filas;   ///< uma fila por setor
    std::map<int, int> m_setorDoAtendimento;                   ///< atendimento -> setor
    std::set<int> m_atendimentosCancelados;                    ///< desistências
    std::map<int, int> m_atendimentoDaReceita;                 ///< receita -> atendimento

    std::unique_ptr<Repositorio> m_banco;    ///< banco SQLite do grupo; nullptr = só memória
    std::string m_erroBanco;                 ///< erro do último salvamento (vazio se deu certo)
    std::string m_ultimoSalvamento;

    void carregarDoBanco();
    void gravarTudoNoBanco();                ///< lança std::runtime_error se o Repositorio recusar

    int m_proximoIdUsuario;
    int m_proximoIdSetor;
    int m_proximoIdLeito;
    int m_proximoIdRecurso;
    int m_proximoIdEspecialidade;
    int m_proximoIdAtendimento;
    int m_proximoIdProcedimento;
    int m_proximoIdMedicamento;
    int m_proximoIdReceita;

    // Verificações de permissão (lançam std::domain_error)
    void exigirAdministrador(Usuario* autor) const;
    void exigirAtendente(Usuario* autor) const;
    void exigirProfissional(Usuario* autor) const;
    void exigirFuncionario(Usuario* autor) const;
    void exigirAtendenteOuProfissional(Usuario* autor) const;
    void exigirProfissionalOuAdministrador(Usuario* autor) const;

    void registrar(Usuario* autor, const std::string& acao, const std::string& regra);
    static void validarTexto(const std::string& valor, const std::string& campo);
    static void validarIdade(int idade);
    static void validarPrioridade(int prioridade);
    void validarCpfUnico(const std::string& cpf) const;
    std::string gerarMatricula() const;

    Setor* escolherSetor(Atendimento* atendimento, int setorId);
    void moverParaFila(Atendimento* atendimento, int novoSetorId);
    void verificarSobrecarga(Setor* setor);

public:
    SistemaHospitalar(const std::string& nomeHospital, const std::string& endereco);
    ~SistemaHospitalar();

    SistemaHospitalar(const SistemaHospitalar&) = delete;
    SistemaHospitalar& operator=(const SistemaHospitalar&) = delete;

    /// Cria setores, equipe, pacientes e uma fila inicial para demonstração
    void carregarDadosDemonstracao();

    static std::string dataHoraAtual();

    // ------------------------------------------------------------ Consultas
    Hospital* getHospital() const;
    const GerenciadorFluxo& getFluxo() const;
    const ServicoNotificacao& getNotificacoes() const;
    const RegistroAuditoria& getAuditoria() const;

    std::vector<Usuario*> listarUsuarios() const;
    const std::vector<std::unique_ptr<Paciente>>& getPacientes() const;
    const std::vector<std::unique_ptr<Funcionario>>& getFuncionarios() const;
    const std::vector<std::unique_ptr<Atendimento>>& getAtendimentos() const;
    const std::vector<std::unique_ptr<Medicamento>>& getMedicamentos() const;

    Usuario* buscarUsuario(int id) const;
    Paciente* buscarPaciente(int id) const;
    Atendimento* buscarAtendimento(int id) const;
    Setor* buscarSetor(int id) const;
    Medicamento* buscarMedicamento(int id) const;
    ProfissionalSaude* buscarProfissional(int id) const;
    LocalLeito buscarLeito(int id) const;
    LocalRecurso buscarRecurso(int id) const;

    /// "administrador", "atendente", "profissional", "paciente" ou "acompanhante"
    std::string tipoUsuario(Usuario* usuario) const;

    FilaAtendimento* filaDoSetor(int setorId) const;
    Setor* setorDoAtendimento(const Atendimento* atendimento) const;
    int posicaoNaFila(const Atendimento* atendimento) const;   ///< 0 se não estiver em fila
    bool foiCancelado(const Atendimento* atendimento) const;
    Leito* leitoDoPaciente(const Paciente* paciente) const;
    /// true se a lotação do setor passou do limite configurado no GerenciadorFluxo
    bool setorSobrecarregado(Setor* setor);
    Atendimento* atendimentoDaReceita(int receitaId) const;
    std::vector<Atendimento*> atendimentosDoPaciente(const Paciente* paciente) const;

    /// Paciente vê só os próprios dados, acompanhante só do seu paciente, funcionário vê todos
    void exigirAcessoAoPaciente(Usuario* autor, const Paciente* paciente) const;
    /// Receita só aparece para o paciente depois que o atendimento foi finalizado
    bool receitaLiberadaParaPaciente(int receitaId) const;

    bool podeGerenciarSetores(Usuario* u) const;
    bool podeGerenciarFila(Usuario* u) const;
    bool podeRealizarAtendimento(Usuario* u) const;
    // ------------------------------------------------------------ Banco de dados (Repositorio)

    /// Abre o banco SQLite. Se ele já tem um hospital salvo, carrega tudo de lá e devolve true;
    /// se está vazio, grava os dados de exemplo e devolve false.
    /// Lança std::runtime_error se o arquivo não puder ser aberto.
    bool usarBanco(const std::string& caminho);
    /// Regrava o estado inteiro numa transação. Não lança: devolve false e guarda o erro.
    /// Leitos ocupados por pacientes fictícios da simulação são gravados como livres.
    bool salvarNoBanco();
    bool temBanco() const;
    const std::string& getErroBanco() const;
    const std::string& getUltimoSalvamento() const;

    /// Só médicos (registro CRM) prescrevem receitas
    static bool ehMedico(const ProfissionalSaude* profissional);

    // Textos usados no JSON da interface e nas colunas de status do banco
    static const char* textoStatus(StatusAtendimento status);
    static const char* textoStatusLeito(StatusLeito status);
    static const char* textoStatusEquipamento(StatusEquipamento status);
    static const char* textoComplexidade(NivelComplexidade complexidade);
    /// "BAIXA", "MEDIA" ou "ALTA" (também aceita 1, 2 e 3). Lança std::invalid_argument se for outro valor
    static NivelComplexidade complexidadeDeTexto(const std::string& texto);

    /// Registra na auditoria uma ação feita fora da fachada (ex.: abrir simulação)
    void registrarAcao(Usuario* autor, const std::string& acao, const std::string& regra);

    // ------------------------------------------------------------ Acesso
    /// Entrada sem senha (protótipo acadêmico): a pessoa escolhe quem é na tela de entrada.
    /// Lança std::out_of_range se o ID não existir.
    Usuario* entrar(int usuarioId);

    // ------------------------------------------------------------ Pessoas
    Paciente* cadastrarPaciente(Usuario* autor, const std::string& nome,
                                const std::string& cpf, int idade);
    Acompanhante* cadastrarAcompanhante(Usuario* autor, int pacienteId, const std::string& nome,
                                        const std::string& cpf, int idade,
                                        const std::string& parentesco);
    ProfissionalSaude* cadastrarProfissional(Usuario* autor, const std::string& nome,
                                             const std::string& cpf, int idade,
                                             const std::string& registro, int setorId,
                                             int especialidadeId);
    Atendente* cadastrarAtendente(Usuario* autor, const std::string& nome,
                                  const std::string& cpf, int idade, int setorId);

    // ------------------------------------------------------------ Estrutura
    Setor* criarSetor(Usuario* autor, const std::string& nome, const std::string& descricao,
                      NivelComplexidade complexidade,
                      int quantidadeLeitos);
    void removerSetor(Usuario* autor, int setorId);
    Leito* adicionarLeito(Usuario* autor, int setorId);
    Especialidade* adicionarEspecialidade(Usuario* autor, int setorId, const std::string& nome,
                                          const std::string& descricao);
    void bloquearLeito(Usuario* autor, int leitoId);
    void desbloquearLeito(Usuario* autor, int leitoId);
    void alocarLeito(Usuario* autor, int leitoId, int pacienteId);
    void liberarLeito(Usuario* autor, int leitoId);

    RecursoHospitalar* adicionarEquipamento(Usuario* autor, int setorId, const std::string& nome,
                                            const std::string& descricao);
    RecursoHospitalar* adicionarMaterial(Usuario* autor, int setorId, const std::string& nome,
                                         const std::string& descricao,
                                         const std::string& unidade, double quantidade);
    /// acao: "reservar", "liberar", "iniciarManutencao" ou "finalizarManutencao"
    void operarEquipamento(Usuario* autor, int recursoId, const std::string& acao);
    /// acao: "retirar" ou "reabastecer"
    void movimentarMaterial(Usuario* autor, int recursoId, const std::string& acao,
                            double quantidade);

    void configurarFluxo(Usuario* autor, int limiteLotacao, int limiteFila, double limiteTempo);

    // ------------------------------------------------------------ Atendimentos
    /// setorId = 0 deixa o GerenciadorFluxo recomendar o setor
    Atendimento* abrirAtendimento(Usuario* autor, int pacienteId, int setorId, int prioridade,
                                  double tempoEstimadoMin);
    Atendimento* chamarProximo(Usuario* autor, int setorId);
    /// Profissional tira o paciente da fila (se ainda estiver nela) e começa a atendê-lo
    void assumirAtendimento(Usuario* autor, int atendimentoId);
    /// Profissional chama o primeiro da fila do setor e já começa o atendimento
    Atendimento* atenderProximo(Usuario* autor, int setorId);
    void alterarPrioridade(Usuario* autor, int atendimentoId, int prioridade);
    Setor* transferirSetor(Usuario* autor, int atendimentoId, int novoSetorId);
    void cancelarAtendimento(Usuario* autor, int atendimentoId);
    void adicionarProcedimento(Usuario* autor, int atendimentoId, const std::string& nome,
                               const std::string& descricao, const std::string& tipo,
                               int duracaoMin);
    void executarProcedimentos(Usuario* autor, int atendimentoId);
    void finalizarAtendimento(Usuario* autor, int atendimentoId);

    // ------------------------------------------------------------ Receitas
    Medicamento* cadastrarMedicamento(Usuario* autor, const std::string& nome,
                                      const std::string& descricao);
    const ReceitaMedica& emitirReceita(Usuario* autor, int atendimentoId,
                                       const std::string& observacoes,
                                       const std::vector<ItemPrescricao>& itens);

    // ------------------------------------------------------------ Relatórios
    std::string gerarRelatorio(Usuario* autor, const std::string& tipo);
    std::string exportarRelatorio(Usuario* autor, const std::string& tipo);
};

#endif
