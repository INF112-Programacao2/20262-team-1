#ifndef API_HOSPITAL_H
#define API_HOSPITAL_H

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "FilaAtendimento.h"
#include "GerenciadorFluxo.h"
#include "RegistroAuditoria.h"
#include "ServicoNotificacao.h"
#include "SimuladorHospitalar.h"
#include "Json.h"
#include "ServidorHttp.h"

class SistemaHospitalar;
class Usuario;
class Paciente;
class Atendimento;
class ReceitaMedica;
class Setor;
class Leito;
class RecursoHospitalar;
class Funcionario;

/**
 * @file ApiHospital.h
 * @brief Rotas REST (JSON) que ligam a interface web ao SistemaHospitalar.
 *
 * Cada rota: identifica quem está logado (cabeçalho X-Sessao), chama a fachada
 * e devolve o resultado em JSON. As exceções da fachada viram códigos HTTP:
 * std::invalid_argument -> 400, std::domain_error (sem permissão) -> 403,
 * std::out_of_range (não encontrado) -> 404.
 */
class ApiHospital {
private:
    using Acao = std::function<Json(const RequisicaoHttp&, Usuario*)>;

    SistemaHospitalar& m_sistema;
    std::map<std::string, int> m_sessoes;   ///< token -> id do usuário

    /// Uma simulação aberta: só objetos das classes do grupo (SimuladorHospitalar, ProcessadorLote,
    /// FilaAtendimento, GerenciadorFluxo, ServicoNotificacao, RegistroAuditoria).
    /// O simulador age sobre os setores do hospital e desfaz tudo ao reiniciar ou encerrar.
    /// Resultado de cada "Chamar próximo" (SimuladorHospitalar::simularProximoAtendimento)
    struct Chamada {
        std::string paciente;
        int prioridade;
        std::string status;      ///< status do Atendimento depois da chamada
        std::string setor;       ///< setor do leito alocado (vazio se não houve leito)
        int leito;               ///< número do leito no setor (0 se não houve)
        std::string resultado;   ///< texto devolvido pelo simulador
    };

    struct Simulacao {
        FilaAtendimento fila;                 ///< fila própria da simulação (não mexe nas filas reais)
        GerenciadorFluxo fluxo;
        ServicoNotificacao notificacoes;
        RegistroAuditoria auditoria;
        /// Pacientes e atendimentos dos lotes, recebidos do ProcessadorLote por liberarPosse()
        std::vector<std::unique_ptr<Paciente>> pacientesLote;
        std::vector<std::unique_ptr<Atendimento>> atendimentosLote;
        std::vector<Chamada> chamadas;
        std::vector<std::string> cenariosSalvos;
        std::unique_ptr<SimuladorHospitalar> simulador;   ///< por último: é destruído primeiro
        Simulacao(int limiteLotacao, int limiteFila, double limiteTempo);
        ~Simulacao();
        /// Tira os atendimentos dos lotes da fila e apaga pacientes e atendimentos
        void descartarLotes();
    };
    std::unique_ptr<Simulacao> m_simulacao;   ///< nullptr se nenhuma simulação estiver aberta

    Simulacao& simulacaoAberta();
    std::vector<Setor*> setoresDoHospital() const;
    Setor* setorPorId(int id) const;
    bool pacienteCadastrado(const Paciente* paciente) const;

    std::string criarToken() const;
    Usuario* usuarioDaSessao(const RequisicaoHttp& requisicao) const;

    /// Envolve uma ação: exige login, trata exceções e monta a resposta
    ServidorHttp::Tratador protegida(Acao acao, int statusSucesso = 200);
    static RespostaHttp respostaErro(int status, const std::string& mensagem);
    static Json corpoJson(const RequisicaoHttp& requisicao);

    // Conversões de objetos do domínio para JSON
    Json jsonUsuario(Usuario* usuario) const;
    Json jsonPacienteResumo(Paciente* paciente) const;
    Json jsonPacienteDetalhe(Paciente* paciente, bool somenteReceitasLiberadas) const;
    Json jsonAtendimento(Atendimento* atendimento) const;
    Json jsonReceita(const ReceitaMedica& receita) const;
    Json jsonSetor(Setor* setor) const;
    Json jsonLeito(Leito* leito, int numero) const;
    Json jsonRecurso(RecursoHospitalar* recurso) const;
    Json jsonFila(Setor* setor) const;
    Json jsonFuncionario(Funcionario* funcionario) const;
    Json jsonPainel() const;
    Json jsonSimulacao() const;
    void registrarRotasSimulacao(ServidorHttp& servidor);

public:
    explicit ApiHospital(SistemaHospitalar& sistema);
    ~ApiHospital();

    void registrarRotas(ServidorHttp& servidor);
};

#endif
