#include "SistemaHospitalar.h"

#include <optional>
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <filesystem>
#include <random>

#include "Equipamento.h"
#include "Especialidade.h"
#include "Leito.h"
#include "Material.h"
#include "Prioridade.h"
#include "Procedimento.h"
#include "RecursoHospitalar.h"
#include "Setor.h"

constexpr int IDADE_MAXIMA = 130;
constexpr int LEITOS_MAXIMOS_POR_SETOR = 100;
constexpr int TAMANHO_CPF = 11;
constexpr const char* PASTA_RELATORIOS = "relatorios";

namespace {

std::string textoPrioridade(int prioridade) {
    switch (prioridade) {
        case 5: return "Emergência";
        case 4: return "Muito urgente";
        case 3: return "Urgente";
        case 2: return "Pouco urgente";
        default: return "Não urgente";
    }
}

std::string somenteDigitos(const std::string& texto) {
    std::string digitos;
    for (char c : texto) {
        if (std::isdigit(static_cast<unsigned char>(c))) {
            digitos += c;
        }
    }
    return digitos;
}

} // namespace


// ================================================================ Construção

SistemaHospitalar::SistemaHospitalar(const std::string& nomeHospital, const std::string& endereco)
    : m_hospital(std::make_unique<Hospital>(nomeHospital, endereco)),
      m_proximoIdUsuario(1),
      m_proximoIdSetor(1),
      m_proximoIdLeito(1),
      m_proximoIdRecurso(1),
      m_proximoIdEspecialidade(1),
      m_proximoIdAtendimento(1),
      m_proximoIdProcedimento(1),
      m_proximoIdMedicamento(1),
      m_proximoIdReceita(1) {}

// As filas e os atendimentos guardam ponteiros uns dos outros, mas todos são
// destruídos juntos aqui; o Hospital apaga os setores (e eles os leitos e recursos)
SistemaHospitalar::~SistemaHospitalar() = default;

std::string SistemaHospitalar::dataHoraAtual() {
    std::time_t agora = std::time(nullptr);
    std::tm* local = std::localtime(&agora);
    if (local == nullptr) {
        return "0000-00-00 00:00";
    }
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%04d-%02d-%02d %02d:%02d",
                  local->tm_year + 1900, local->tm_mon + 1, local->tm_mday,
                  local->tm_hour, local->tm_min);
    return buffer;
}


// ================================================================ Permissões

void SistemaHospitalar::exigirAdministrador(Usuario* autor) const {
    if (!m_controle.podeGerenciarSetores(autor)) {
        throw std::domain_error("Apenas administradores podem fazer esta operação.");
    }
}

void SistemaHospitalar::exigirAtendente(Usuario* autor) const {
    if (!m_controle.podeGerenciarFila(autor)) {
        throw std::domain_error("Apenas atendentes da recepção podem fazer esta operação.");
    }
}

void SistemaHospitalar::exigirProfissional(Usuario* autor) const {
    if (!m_controle.podeRealizarAtendimento(autor)) {
        throw std::domain_error("Apenas profissionais de saúde podem fazer esta operação.");
    }
}

void SistemaHospitalar::exigirFuncionario(Usuario* autor) const {
    if (dynamic_cast<Funcionario*>(autor) == nullptr) {
        throw std::domain_error("Apenas funcionários do hospital podem acessar esta informação.");
    }
}

void SistemaHospitalar::exigirAtendenteOuProfissional(Usuario* autor) const {
    if (!m_controle.podeGerenciarFila(autor) && !m_controle.podeRealizarAtendimento(autor)) {
        throw std::domain_error("Apenas atendentes ou profissionais de saúde podem fazer esta operação.");
    }
}

void SistemaHospitalar::exigirProfissionalOuAdministrador(Usuario* autor) const {
    if (!m_controle.podeRealizarAtendimento(autor) && !m_controle.podeGerenciarSetores(autor)) {
        throw std::domain_error("Apenas profissionais de saúde ou administradores podem fazer esta operação.");
    }
}

void SistemaHospitalar::exigirAcessoAoPaciente(Usuario* autor, const Paciente* paciente) const {
    if (dynamic_cast<Funcionario*>(autor) != nullptr) {
        return;
    }
    if (autor != nullptr && autor == paciente) {
        return;
    }
    auto* acompanhante = dynamic_cast<Acompanhante*>(autor);
    if (acompanhante != nullptr && acompanhante->getPaciente() == paciente) {
        return;
    }
    throw std::domain_error("Você só pode ver os dados do seu próprio atendimento.");
}

const char* SistemaHospitalar::textoStatus(StatusAtendimento status) {
    switch (status) {
        case StatusAtendimento::EM_ESPERA:      return "EM_ESPERA";
        case StatusAtendimento::EM_ATENDIMENTO: return "EM_ATENDIMENTO";
        case StatusAtendimento::FINALIZADO:     return "FINALIZADO";
    }
    return "FINALIZADO";
}

const char* SistemaHospitalar::textoStatusLeito(StatusLeito status) {
    switch (status) {
        case StatusLeito::DISPONIVEL: return "DISPONIVEL";
        case StatusLeito::OCUPADO:    return "OCUPADO";
        case StatusLeito::BLOQUEADO:  return "BLOQUEADO";
    }
    return "BLOQUEADO";
}

const char* SistemaHospitalar::textoStatusEquipamento(StatusEquipamento status) {
    switch (status) {
        case StatusEquipamento::DISPONIVEL:    return "DISPONIVEL";
        case StatusEquipamento::EM_USO:        return "EM_USO";
        case StatusEquipamento::EM_MANUTENCAO: return "EM_MANUTENCAO";
    }
    return "EM_MANUTENCAO";
}

const char* SistemaHospitalar::textoComplexidade(NivelComplexidade complexidade) {
    switch (complexidade) {
        case NivelComplexidade::BAIXA: return "BAIXA";
        case NivelComplexidade::MEDIA: return "MEDIA";
        case NivelComplexidade::ALTA:  return "ALTA";
    }
    return "MEDIA";
}

NivelComplexidade SistemaHospitalar::complexidadeDeTexto(const std::string& texto) {
    if (texto == "BAIXA" || texto == "1") return NivelComplexidade::BAIXA;
    if (texto == "MEDIA" || texto == "2") return NivelComplexidade::MEDIA;
    if (texto == "ALTA" || texto == "3") return NivelComplexidade::ALTA;
    throw std::invalid_argument("Complexidade inválida: use BAIXA, MEDIA ou ALTA.");
}

bool SistemaHospitalar::ehMedico(const ProfissionalSaude* profissional) {
    return profissional != nullptr && profissional->getRegistro().rfind("CRM", 0) == 0;
}

bool SistemaHospitalar::podeGerenciarSetores(Usuario* u) const {
    return m_controle.podeGerenciarSetores(u);
}

bool SistemaHospitalar::podeGerenciarFila(Usuario* u) const {
    return m_controle.podeGerenciarFila(u);
}

bool SistemaHospitalar::podeRealizarAtendimento(Usuario* u) const {
    return m_controle.podeRealizarAtendimento(u);
}


// ================================================================ Validações

void SistemaHospitalar::registrar(Usuario* autor, const std::string& acao, const std::string& regra) {
    std::string quem = (autor != nullptr) ? autor->getNome() + ": " : "";
    m_auditoria.registrarDecisao(quem + acao, regra);
}

void SistemaHospitalar::registrarAcao(Usuario* autor, const std::string& acao, const std::string& regra) {
    registrar(autor, acao, regra);
}

void SistemaHospitalar::validarTexto(const std::string& valor, const std::string& campo) {
    if (valor.find_first_not_of(" \t") == std::string::npos) {
        throw std::invalid_argument("Preencha o campo " + campo + ".");
    }
}

void SistemaHospitalar::validarIdade(int idade) {
    if (idade < 0 || idade > IDADE_MAXIMA) {
        throw std::invalid_argument("Idade inválida: informe um valor entre 0 e " +
                            std::to_string(IDADE_MAXIMA) + ".");
    }
}

void SistemaHospitalar::validarPrioridade(int prioridade) {
    if (prioridade < PRIORIDADE_MINIMA || prioridade > PRIORIDADE_MAXIMA) {
        throw std::invalid_argument("Prioridade inválida: use um valor de 1 (não urgente) a 5 (emergência).");
    }
}

void SistemaHospitalar::validarCpfUnico(const std::string& cpf) const {
    if (somenteDigitos(cpf).size() != TAMANHO_CPF) {
        throw std::invalid_argument("CPF inválido: informe os 11 dígitos.");
    }
    for (Usuario* u : listarUsuarios()) {
        if (somenteDigitos(u->getCpf()) == somenteDigitos(cpf)) {
            throw std::invalid_argument("Já existe uma pessoa cadastrada com este CPF (" + u->getNome() + ").");
        }
    }
}

std::string SistemaHospitalar::gerarMatricula() const {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "HU-%04d", static_cast<int>(m_funcionarios.size()) + 1);
    return buffer;
}


// ================================================================ Consultas

Hospital* SistemaHospitalar::getHospital() const {
    return m_hospital.get();
}

const GerenciadorFluxo& SistemaHospitalar::getFluxo() const {
    return m_fluxo;
}

const ServicoNotificacao& SistemaHospitalar::getNotificacoes() const {
    return m_notificacoes;
}

const RegistroAuditoria& SistemaHospitalar::getAuditoria() const {
    return m_auditoria;
}

std::vector<Usuario*> SistemaHospitalar::listarUsuarios() const {
    std::vector<Usuario*> usuarios;
    for (const auto& f : m_funcionarios) usuarios.push_back(f.get());
    for (const auto& p : m_pacientes) usuarios.push_back(p.get());
    for (const auto& a : m_acompanhantes) usuarios.push_back(a.get());
    return usuarios;
}

const std::vector<std::unique_ptr<Paciente>>& SistemaHospitalar::getPacientes() const {
    return m_pacientes;
}

const std::vector<std::unique_ptr<Funcionario>>& SistemaHospitalar::getFuncionarios() const {
    return m_funcionarios;
}

const std::vector<std::unique_ptr<Atendimento>>& SistemaHospitalar::getAtendimentos() const {
    return m_atendimentos;
}

const std::vector<std::unique_ptr<Medicamento>>& SistemaHospitalar::getMedicamentos() const {
    return m_medicamentos;
}

Usuario* SistemaHospitalar::buscarUsuario(int id) const {
    for (Usuario* u : listarUsuarios()) {
        if (u->getId() == id) {
            return u;
        }
    }
    throw std::out_of_range("Usuário #" + std::to_string(id) + " não encontrado.");
}

Paciente* SistemaHospitalar::buscarPaciente(int id) const {
    for (const auto& p : m_pacientes) {
        if (p->getId() == id) {
            return p.get();
        }
    }
    throw std::out_of_range("Paciente #" + std::to_string(id) + " não encontrado.");
}

Atendimento* SistemaHospitalar::buscarAtendimento(int id) const {
    for (const auto& a : m_atendimentos) {
        if (a->getId() == id) {
            return a.get();
        }
    }
    throw std::out_of_range("Atendimento #" + std::to_string(id) + " não encontrado.");
}

Setor* SistemaHospitalar::buscarSetor(int id) const {
    Setor* setor = m_hospital->buscarSetor(id);
    if (setor == nullptr) {
        throw std::out_of_range("Setor #" + std::to_string(id) + " não encontrado.");
    }
    return setor;
}

Medicamento* SistemaHospitalar::buscarMedicamento(int id) const {
    for (const auto& m : m_medicamentos) {
        if (m->getId() == id) {
            return m.get();
        }
    }
    throw std::out_of_range("Medicamento #" + std::to_string(id) + " não encontrado.");
}

ProfissionalSaude* SistemaHospitalar::buscarProfissional(int id) const {
    auto* profissional = dynamic_cast<ProfissionalSaude*>(buscarUsuario(id));
    if (profissional == nullptr) {
        throw std::out_of_range("Profissional de saúde #" + std::to_string(id) + " não encontrado.");
    }
    return profissional;
}

LocalLeito SistemaHospitalar::buscarLeito(int id) const {
    for (Setor* setor : m_hospital->getSetores()) {
        Leito* leito = setor->buscarLeito(id);
        if (leito != nullptr) {
            return {setor, leito};
        }
    }
    throw std::out_of_range("Leito #" + std::to_string(id) + " não encontrado.");
}

LocalRecurso SistemaHospitalar::buscarRecurso(int id) const {
    for (Setor* setor : m_hospital->getSetores()) {
        RecursoHospitalar* recurso = setor->buscarRecurso(id);
        if (recurso != nullptr) {
            return {setor, recurso};
        }
    }
    throw std::out_of_range("Recurso #" + std::to_string(id) + " não encontrado.");
}

std::string SistemaHospitalar::tipoUsuario(Usuario* usuario) const {
    if (dynamic_cast<Administrador*>(usuario)) return "administrador";
    if (dynamic_cast<Atendente*>(usuario)) return "atendente";
    if (dynamic_cast<ProfissionalSaude*>(usuario)) return "profissional";
    if (dynamic_cast<Paciente*>(usuario)) return "paciente";
    if (dynamic_cast<Acompanhante*>(usuario)) return "acompanhante";
    return "desconhecido";
}

FilaAtendimento* SistemaHospitalar::filaDoSetor(int setorId) const {
    auto it = m_filas.find(setorId);
    if (it == m_filas.end()) {
        throw std::out_of_range("O setor #" + std::to_string(setorId) + " não tem fila de atendimento.");
    }
    return it->second.get();
}

Setor* SistemaHospitalar::setorDoAtendimento(const Atendimento* atendimento) const {
    auto it = m_setorDoAtendimento.find(atendimento->getId());
    if (it == m_setorDoAtendimento.end()) {
        return nullptr;
    }
    return m_hospital->buscarSetor(it->second);
}

int SistemaHospitalar::posicaoNaFila(const Atendimento* atendimento) const {
    FilaAtendimento* fila = atendimento->getFila();
    if (fila == nullptr) {
        return 0;
    }
    const auto& itens = fila->getFila();
    auto it = std::find(itens.begin(), itens.end(), atendimento);
    return it == itens.end() ? 0 : static_cast<int>(it - itens.begin()) + 1;
}

bool SistemaHospitalar::foiCancelado(const Atendimento* atendimento) const {
    return m_atendimentosCancelados.count(atendimento->getId()) > 0;
}

Leito* SistemaHospitalar::leitoDoPaciente(const Paciente* paciente) const {
    for (Setor* setor : m_hospital->getSetores()) {
        for (Leito* leito : setor->getLeitos()) {
            if (leito->getPaciente() == paciente) {
                return leito;
            }
        }
    }
    return nullptr;
}

bool SistemaHospitalar::setorSobrecarregado(Setor* setor) {
    return setor->getCapacidade() > 0 && m_fluxo.monitorarSobrecargas(setor);
}

Atendimento* SistemaHospitalar::atendimentoDaReceita(int receitaId) const {
    auto it = m_atendimentoDaReceita.find(receitaId);
    if (it == m_atendimentoDaReceita.end()) {
        return nullptr;
    }
    return buscarAtendimento(it->second);
}

std::vector<Atendimento*> SistemaHospitalar::atendimentosDoPaciente(const Paciente* paciente) const {
    return paciente->getAtendimentos();
}

bool SistemaHospitalar::receitaLiberadaParaPaciente(int receitaId) const {
    Atendimento* atendimento = atendimentoDaReceita(receitaId);
    return atendimento != nullptr && atendimento->getStatus() == StatusAtendimento::FINALIZADO;
}


// ================================================================ Acesso

Usuario* SistemaHospitalar::entrar(int usuarioId) {
    Usuario* usuario = buscarUsuario(usuarioId);   // lança std::out_of_range se não existir
    registrar(usuario, "Entrou no sistema", "");
    return usuario;
}


// ================================================================ Pessoas

Paciente* SistemaHospitalar::cadastrarPaciente(Usuario* autor, const std::string& nome,
                                               const std::string& cpf, int idade) {
    exigirAtendente(autor);
    validarTexto(nome, "nome");
    validarIdade(idade);
    validarCpfUnico(cpf);

    m_pacientes.push_back(std::make_unique<Paciente>(m_proximoIdUsuario++, nome, cpf, idade));
    Paciente* paciente = m_pacientes.back().get();
    registrar(autor, "Cadastrou o paciente " + nome, "Cadastro feito pela recepção");
    return paciente;
}

Acompanhante* SistemaHospitalar::cadastrarAcompanhante(Usuario* autor, int pacienteId,
                                                       const std::string& nome,
                                                       const std::string& cpf, int idade,
                                                       const std::string& parentesco) {
    exigirAtendente(autor);
    Paciente* paciente = buscarPaciente(pacienteId);
    if (paciente->temAcompanhante()) {
        throw std::invalid_argument(paciente->getNome() + " já tem um acompanhante registrado.");
    }
    validarTexto(nome, "nome");
    validarTexto(parentesco, "parentesco");
    validarIdade(idade);
    validarCpfUnico(cpf);

    m_acompanhantes.push_back(
        std::make_unique<Acompanhante>(m_proximoIdUsuario++, nome, cpf, idade, parentesco));
    Acompanhante* acompanhante = m_acompanhantes.back().get();
    acompanhante->setPaciente(paciente);
    paciente->setAcompanhante(acompanhante);
    registrar(autor, "Registrou " + nome + " como acompanhante de " + paciente->getNome(),
              "Acompanhante só vê os dados do paciente vinculado");
    return acompanhante;
}

ProfissionalSaude* SistemaHospitalar::cadastrarProfissional(Usuario* autor, const std::string& nome,
                                                            const std::string& cpf, int idade,
                                                            const std::string& registro,
                                                            int setorId, int especialidadeId) {
    exigirAdministrador(autor);
    validarTexto(nome, "nome");
    validarTexto(registro, "registro profissional (CRM/COREN)");
    // O banco separa médicos (tabela Medico) de enfermeiros (tabela Enfermeiro) pelo registro
    if (registro.rfind("CRM", 0) != 0 && registro.rfind("COREN", 0) != 0) {
        throw std::invalid_argument("O registro deve começar com CRM (médico) ou COREN (enfermagem). Ex.: CRM-MG 12345.");
    }
    validarIdade(idade);
    validarCpfUnico(cpf);

    Setor* setor = (setorId > 0) ? buscarSetor(setorId) : nullptr;
    Especialidade* especialidade = nullptr;
    if (especialidadeId > 0) {
        if (setor == nullptr) {
            throw std::invalid_argument("Escolha o setor antes da especialidade.");
        }
        especialidade = setor->buscarEspecialidade(especialidadeId);
        if (especialidade == nullptr) {
            throw std::invalid_argument("A especialidade escolhida não pertence ao setor " + setor->getNome() + ".");
        }
    }

    auto profissional = std::make_unique<ProfissionalSaude>(
        m_proximoIdUsuario++, nome, cpf, idade, gerarMatricula(), registro, especialidade);
    profissional->setSetor(setor);
    ProfissionalSaude* ptr = profissional.get();
    m_funcionarios.push_back(std::move(profissional));
    registrar(autor, "Cadastrou o profissional de saúde " + nome, "Gestão de usuários pelo administrador");
    return ptr;
}

Atendente* SistemaHospitalar::cadastrarAtendente(Usuario* autor, const std::string& nome,
                                                 const std::string& cpf, int idade, int setorId) {
    exigirAdministrador(autor);
    validarTexto(nome, "nome");
    validarIdade(idade);
    validarCpfUnico(cpf);
    Setor* setor = (setorId > 0) ? buscarSetor(setorId) : nullptr;

    auto atendente = std::make_unique<Atendente>(m_proximoIdUsuario++, nome, cpf, idade, gerarMatricula());
    atendente->setSetor(setor);
    Atendente* ptr = atendente.get();
    m_funcionarios.push_back(std::move(atendente));
    registrar(autor, "Cadastrou o atendente " + nome, "Gestão de usuários pelo administrador");
    return ptr;
}


// ================================================================ Estrutura

Setor* SistemaHospitalar::criarSetor(Usuario* autor, const std::string& nome,
                                     const std::string& descricao, NivelComplexidade complexidade,
                                     int quantidadeLeitos) {
    exigirAdministrador(autor);
    validarTexto(nome, "nome do setor");
    if (quantidadeLeitos < 0 || quantidadeLeitos > LEITOS_MAXIMOS_POR_SETOR) {
        throw std::invalid_argument("Quantidade de leitos inválida: use de 0 a " +
                            std::to_string(LEITOS_MAXIMOS_POR_SETOR) + ".");
    }

    Setor* setor = new Setor(m_proximoIdSetor++, nome, descricao, complexidade);
    for (int i = 0; i < quantidadeLeitos; i++) {
        setor->adicionarLeito(new Leito(m_proximoIdLeito++));
    }
    // O hospital passa a ser dono do setor
    dynamic_cast<Administrador*>(autor)->adicionarSetor(m_hospital.get(), setor);
    m_filas[setor->getId()] = std::make_unique<FilaAtendimento>();

    registrar(autor, "Criou o setor " + nome + " (complexidade " + textoComplexidade(complexidade) + ") com " +
                         std::to_string(quantidadeLeitos) + " leitos",
              "Cada setor mantem sua propria fila");
    return setor;
}

void SistemaHospitalar::removerSetor(Usuario* autor, int setorId) {
    exigirAdministrador(autor);
    Setor* setor = buscarSetor(setorId);

    if (!filaDoSetor(setorId)->estaVazia()) {
        throw std::invalid_argument("O setor " + setor->getNome() + " ainda tem pacientes na fila.");
    }
    for (Leito* leito : setor->getLeitos()) {
        if (leito->getStatus() == StatusLeito::OCUPADO) {
            throw std::invalid_argument("O setor " + setor->getNome() + " ainda tem leitos ocupados.");
        }
    }
    for (const auto& a : m_atendimentos) {
        if (a->getStatus() == StatusAtendimento::EM_ATENDIMENTO && setorDoAtendimento(a.get()) == setor) {
            throw std::invalid_argument("O setor " + setor->getNome() + " ainda tem atendimentos em andamento.");
        }
    }

    // Ninguém pode continuar apontando para o setor (ou suas especialidades) depois de apagado
    const auto& especialidades = setor->getEspecialidades();
    for (const auto& f : m_funcionarios) {
        if (f->temSetor() && f->getSetorId() == setorId) {
            f->setSetor(nullptr);
        }
        auto* profissional = dynamic_cast<ProfissionalSaude*>(f.get());
        if (profissional == nullptr || !profissional->temEspecialidade()) continue;
        for (Especialidade* e : especialidades) {
            if (e->getId() == profissional->getEspecialidadeId()) {
                profissional->setEspecialidade(nullptr);
            }
        }
    }
    for (auto it = m_setorDoAtendimento.begin(); it != m_setorDoAtendimento.end();) {
        it = (it->second == setorId) ? m_setorDoAtendimento.erase(it) : std::next(it);
    }

    std::string nome = setor->getNome();
    m_filas.erase(setorId);
    dynamic_cast<Administrador*>(autor)->removerSetor(m_hospital.get(), setorId);
    registrar(autor, "Removeu o setor " + nome, "Setor só pode ser removido sem fila, leitos ocupados ou atendimentos");
}

Leito* SistemaHospitalar::adicionarLeito(Usuario* autor, int setorId) {
    exigirAdministrador(autor);
    Setor* setor = buscarSetor(setorId);
    if (setor->getCapacidade() >= LEITOS_MAXIMOS_POR_SETOR) {
        throw std::invalid_argument("O setor já atingiu o limite de " + std::to_string(LEITOS_MAXIMOS_POR_SETOR) + " leitos.");
    }
    Leito* leito = new Leito(m_proximoIdLeito++);
    setor->adicionarLeito(leito);
    registrar(autor, "Adicionou um leito ao setor " + setor->getNome(), "Capacidade do setor = número de leitos");
    return leito;
}

Especialidade* SistemaHospitalar::adicionarEspecialidade(Usuario* autor, int setorId,
                                                         const std::string& nome,
                                                         const std::string& descricao) {
    exigirAdministrador(autor);
    Setor* setor = buscarSetor(setorId);
    validarTexto(nome, "nome da especialidade");
    Especialidade* especialidade = new Especialidade(m_proximoIdEspecialidade++, nome, descricao);
    setor->adicionarEspecialidade(especialidade);
    registrar(autor, "Adicionou a especialidade " + nome + " ao setor " + setor->getNome(), "");
    return especialidade;
}

void SistemaHospitalar::bloquearLeito(Usuario* autor, int leitoId) {
    exigirAdministrador(autor);
    LocalLeito local = buscarLeito(leitoId);
    if (local.leito->getStatus() != StatusLeito::DISPONIVEL) {
        throw std::invalid_argument("Só é possível bloquear um leito livre.");
    }
    local.leito->bloquear();
    registrar(autor, "Bloqueou o leito #" + std::to_string(leitoId) + " (" + local.setor->getNome() + ")",
              "Leito bloqueado conta como indisponível na lotação");
}

void SistemaHospitalar::desbloquearLeito(Usuario* autor, int leitoId) {
    exigirAdministrador(autor);
    LocalLeito local = buscarLeito(leitoId);
    if (local.leito->getStatus() != StatusLeito::BLOQUEADO) {
        throw std::invalid_argument("Este leito não está bloqueado.");
    }
    local.leito->desbloquear();
    registrar(autor, "Desbloqueou o leito #" + std::to_string(leitoId) + " (" + local.setor->getNome() + ")", "");
}

void SistemaHospitalar::verificarSobrecarga(Setor* setor) {
    if (m_fluxo.monitorarSobrecargas(setor)) {
        m_notificacoes.alertarSobrecarga(setor);
        m_auditoria.registrarDecisao("Alerta de sobrecarga no setor " + setor->getNome(),
                                     "Lotação >= " + std::to_string(m_fluxo.getLimiteLotacaoAlerta()) + "%");
    }
}

void SistemaHospitalar::alocarLeito(Usuario* autor, int leitoId, int pacienteId) {
    exigirProfissional(autor);
    LocalLeito local = buscarLeito(leitoId);
    Paciente* paciente = buscarPaciente(pacienteId);

    if (local.leito->getStatus() == StatusLeito::OCUPADO) {
        throw std::invalid_argument("Este leito já está ocupado.");
    }
    if (local.leito->getStatus() == StatusLeito::BLOQUEADO) {
        throw std::invalid_argument("Este leito está bloqueado.");
    }
    if (leitoDoPaciente(paciente) != nullptr) {
        throw std::invalid_argument(paciente->getNome() + " já está internado em outro leito.");
    }

    local.leito->alocarPaciente(paciente);
    registrar(autor, "Internou " + paciente->getNome() + " no leito #" + std::to_string(leitoId) +
                     " (" + local.setor->getNome() + ")", "Leito precisa estar disponível");
    verificarSobrecarga(local.setor);
}

void SistemaHospitalar::liberarLeito(Usuario* autor, int leitoId) {
    exigirProfissional(autor);
    LocalLeito local = buscarLeito(leitoId);
    if (local.leito->getStatus() != StatusLeito::OCUPADO) {
        throw std::invalid_argument("Este leito não está ocupado.");
    }
    std::string nome = local.leito->getPaciente()->getNome();
    local.leito->liberar();
    registrar(autor, "Deu alta de leito a " + nome + " (leito #" + std::to_string(leitoId) + ")", "");
}

RecursoHospitalar* SistemaHospitalar::adicionarEquipamento(Usuario* autor, int setorId,
                                                           const std::string& nome,
                                                           const std::string& descricao) {
    exigirAdministrador(autor);
    Setor* setor = buscarSetor(setorId);
    validarTexto(nome, "nome do equipamento");
    Equipamento* equipamento = new Equipamento(m_proximoIdRecurso++, nome, descricao);
    setor->adicionarRecurso(equipamento);
    registrar(autor, "Adicionou o equipamento " + nome + " ao setor " + setor->getNome(), "");
    return equipamento;
}

RecursoHospitalar* SistemaHospitalar::adicionarMaterial(Usuario* autor, int setorId,
                                                        const std::string& nome,
                                                        const std::string& descricao,
                                                        const std::string& unidade,
                                                        double quantidade) {
    exigirAdministrador(autor);
    Setor* setor = buscarSetor(setorId);
    validarTexto(nome, "nome do material");
    validarTexto(unidade, "unidade de medida");
    if (quantidade < 0) {
        throw std::invalid_argument("A quantidade inicial não pode ser negativa.");
    }
    Material* material = new Material(m_proximoIdRecurso++, nome, descricao, unidade, quantidade);
    setor->adicionarRecurso(material);
    registrar(autor, "Adicionou o material " + nome + " ao setor " + setor->getNome(), "");
    return material;
}

void SistemaHospitalar::operarEquipamento(Usuario* autor, int recursoId, const std::string& acao) {
    LocalRecurso local = buscarRecurso(recursoId);
    auto* equipamento = dynamic_cast<Equipamento*>(local.recurso);
    if (equipamento == nullptr) {
        throw std::invalid_argument(local.recurso->getNome() + " não é um equipamento.");
    }
    StatusEquipamento status = equipamento->getStatus();

    if (acao == "reservar") {
        exigirProfissionalOuAdministrador(autor);
        if (status != StatusEquipamento::DISPONIVEL) {
            throw std::invalid_argument("O equipamento não está disponível para uso.");
        }
        equipamento->reservar();
    } else if (acao == "liberar") {
        exigirProfissionalOuAdministrador(autor);
        if (status != StatusEquipamento::EM_USO) {
            throw std::invalid_argument("O equipamento não está em uso.");
        }
        equipamento->liberar();
    } else if (acao == "iniciarManutencao") {
        exigirAdministrador(autor);
        if (status != StatusEquipamento::DISPONIVEL) {
            throw std::invalid_argument("Libere o equipamento antes de enviar para manutenção.");
        }
        equipamento->iniciarManutencao();
    } else if (acao == "finalizarManutencao") {
        exigirAdministrador(autor);
        if (status != StatusEquipamento::EM_MANUTENCAO) {
            throw std::invalid_argument("O equipamento não está em manutenção.");
        }
        equipamento->finalizarManutencao();
    } else {
        throw std::invalid_argument("Ação de equipamento desconhecida: " + acao);
    }
    registrar(autor, "Equipamento " + equipamento->getNome() + ": " + acao, "");
}

void SistemaHospitalar::movimentarMaterial(Usuario* autor, int recursoId, const std::string& acao,
                                           double quantidade) {
    LocalRecurso local = buscarRecurso(recursoId);
    auto* material = dynamic_cast<Material*>(local.recurso);
    if (material == nullptr) {
        throw std::invalid_argument(local.recurso->getNome() + " não é um material.");
    }
    if (quantidade <= 0) {
        throw std::invalid_argument("Informe uma quantidade maior que zero.");
    }

    if (acao == "retirar") {
        exigirProfissionalOuAdministrador(autor);
        if (quantidade > material->getQuantidade()) {
            throw std::invalid_argument("Estoque insuficiente de " + material->getNome() + ".");
        }
        material->retirar(quantidade);
    } else if (acao == "reabastecer") {
        exigirAdministrador(autor);
        material->reabastecer(quantidade);
    } else {
        throw std::invalid_argument("Ação de material desconhecida: " + acao);
    }
    char qtd[32];
    std::snprintf(qtd, sizeof(qtd), "%g", quantidade);
    registrar(autor, "Material " + material->getNome() + ": " + acao + " " + qtd + " " +
                     material->getUnidadeMedida(), "");
}

void SistemaHospitalar::configurarFluxo(Usuario* autor, int limiteLotacao, int limiteFila,
                                        double limiteTempo) {
    exigirAdministrador(autor);
    if (limiteLotacao < 1 || limiteLotacao > 100) {
        throw std::invalid_argument("O limite de lotação deve ficar entre 1% e 100%.");
    }
    if (limiteFila < 1 || limiteTempo <= 0) {
        throw std::invalid_argument("Os limites da fila precisam ser maiores que zero.");
    }
    m_fluxo.setLimiteLotacaoAlerta(limiteLotacao);
    m_fluxo.setLimitesFila(limiteFila, limiteTempo);
    registrar(autor, "Alterou os limites de alerta do fluxo", "Lotação " + std::to_string(limiteLotacao) +
              "%, fila " + std::to_string(limiteFila) + " pacientes");
}


// ================================================================ Atendimentos

Setor* SistemaHospitalar::escolherSetor(Atendimento* atendimento, int setorId) {
    if (setorId > 0) {
        return buscarSetor(setorId);
    }
    Setor* recomendado = m_fluxo.recomendarProximoSetor(atendimento, m_hospital->getSetores());
    if (recomendado == nullptr) {
        throw std::invalid_argument("Nenhum setor tem capacidade livre agora. Escolha um setor manualmente.");
    }
    return recomendado;
}

Atendimento* SistemaHospitalar::abrirAtendimento(Usuario* autor, int pacienteId, int setorId,
                                                 int prioridade, double tempoEstimadoMin) {
    exigirAtendente(autor);
    Paciente* paciente = buscarPaciente(pacienteId);
    validarPrioridade(prioridade);
    if (tempoEstimadoMin <= 0) {
        throw std::invalid_argument("Informe o tempo estimado do atendimento em minutos.");
    }
    if (paciente->getAtendimentoAtual() != nullptr) {
        throw std::invalid_argument(paciente->getNome() + " já tem um atendimento em andamento.");
    }

    auto atendimento = std::make_unique<Atendimento>(prioridade, tempoEstimadoMin,
                                                     std::to_string(paciente->getId()),
                                                     m_proximoIdAtendimento, dataHoraAtual(), paciente);
    Setor* setor = escolherSetor(atendimento.get(), setorId);
    m_proximoIdAtendimento++;

    Atendimento* ptr = atendimento.get();
    m_atendimentos.push_back(std::move(atendimento));

    paciente->adicionarAtendimento(ptr);
    paciente->atualizarPrioridade(static_cast<Prioridade>(prioridade));
    FilaAtendimento* fila = filaDoSetor(setor->getId());
    dynamic_cast<Atendente*>(autor)->encaminharParaFila(ptr, fila);
    m_setorDoAtendimento[ptr->getId()] = setor->getId();

    registrar(autor, "Abriu o atendimento #" + std::to_string(ptr->getId()) + " de " + paciente->getNome() +
                     " na fila de " + setor->getNome(),
              setorId > 0 ? "Setor escolhido pela recepção"
                          : "Setor recomendado pelo GerenciadorFluxo (menor lotação)");

    std::string diagnostico = m_fluxo.detectarGargalos(fila);
    if (diagnostico.rfind("Gargalo", 0) == 0) {
        m_notificacoes.enviarNotificacao(autor, setor->getNome() + ": " + diagnostico);
    }
    return ptr;
}

Atendimento* SistemaHospitalar::chamarProximo(Usuario* autor, int setorId) {
    exigirAtendente(autor);
    Setor* setor = buscarSetor(setorId);
    FilaAtendimento* fila = filaDoSetor(setorId);
    if (fila->estaVazia()) {
        throw std::invalid_argument("A fila de " + setor->getNome() + " está vazia.");
    }

    Atendimento* atendimento = dynamic_cast<Atendente*>(autor)->chamarProximo(fila);
    Paciente* paciente = atendimento->getPaciente();
    m_notificacoes.chamarPaciente(paciente);
    if (paciente != nullptr) {
        m_notificacoes.enviarNotificacao(paciente, paciente->getNome() + ", dirija-se ao atendimento em " +
                                                   setor->getNome() + ".");
    }
    registrar(autor, "Chamou " + (paciente ? paciente->getNome() : std::string("paciente")) +
                     " (atendimento #" + std::to_string(atendimento->getId()) + ")",
              "Fila ordenada por prioridade: " + textoPrioridade(atendimento->getPrioridade()));
    return atendimento;
}

void SistemaHospitalar::assumirAtendimento(Usuario* autor, int atendimentoId) {
    exigirProfissional(autor);
    Atendimento* atendimento = buscarAtendimento(atendimentoId);
    if (atendimento->getStatus() == StatusAtendimento::FINALIZADO) {
        throw std::invalid_argument("Este atendimento já foi finalizado.");
    }

    bool estavaNaFila = atendimento->getStatus() == StatusAtendimento::EM_ESPERA;
    if (estavaNaFila && atendimento->getFila() != nullptr) {
        atendimento->getFila()->removerAtendimento(atendimento);
        atendimento->setFila(nullptr);
    }

    // realizarAtendimento coloca o profissional na equipe e passa para EM_ATENDIMENTO
    auto* profissional = dynamic_cast<ProfissionalSaude*>(autor);
    if (!profissional->realizarAtendimento(atendimento)) {
        throw std::invalid_argument("Não foi possível iniciar este atendimento.");
    }

    Paciente* paciente = atendimento->getPaciente();
    if (estavaNaFila && paciente != nullptr) {
        m_notificacoes.chamarPaciente(paciente);
        Setor* setor = setorDoAtendimento(atendimento);
        m_notificacoes.enviarNotificacao(paciente, paciente->getNome() + ", dirija-se ao atendimento" +
            (setor ? " em " + setor->getNome() : std::string("")) + " com " + autor->getNome() + ".");
    }
    registrar(autor, (estavaNaFila ? "Iniciou o atendimento #" : "Entrou na equipe do atendimento #") +
                     std::to_string(atendimentoId),
              estavaNaFila ? "Paciente saiu da fila e passou para em atendimento" : "");
}

Atendimento* SistemaHospitalar::atenderProximo(Usuario* autor, int setorId) {
    exigirProfissional(autor);
    Setor* setor = buscarSetor(setorId);
    FilaAtendimento* fila = filaDoSetor(setorId);
    if (fila->estaVazia()) {
        throw std::invalid_argument("A fila de " + setor->getNome() + " está vazia.");
    }
    // O primeiro da fila é o de maior prioridade (a fila já fica ordenada)
    Atendimento* proximo = fila->getFila().front();
    assumirAtendimento(autor, proximo->getId());
    return proximo;
}

void SistemaHospitalar::alterarPrioridade(Usuario* autor, int atendimentoId, int prioridade) {
    exigirAtendenteOuProfissional(autor);
    Atendimento* atendimento = buscarAtendimento(atendimentoId);
    validarPrioridade(prioridade);
    if (atendimento->getStatus() == StatusAtendimento::FINALIZADO) {
        throw std::invalid_argument("Não é possível mudar a prioridade de um atendimento finalizado.");
    }
    int anterior = atendimento->getPrioridade();

    // Pelo paciente, a fila já e reorganizada automaticamente
    Paciente* paciente = atendimento->getPaciente();
    if (paciente != nullptr && paciente->getAtendimentoAtual() == atendimento) {
        paciente->atualizarPrioridade(static_cast<Prioridade>(prioridade));
    } else {
        atendimento->setPrioridade(prioridade);
        if (atendimento->getFila() != nullptr) {
            atendimento->getFila()->reorganizarFila();
        }
    }

    registrar(autor, "Prioridade do atendimento #" + std::to_string(atendimentoId) + ": " +
                     textoPrioridade(anterior) + " -> " + textoPrioridade(prioridade),
              "Fila reorganizada por prioridade");
    if (prioridade > anterior && m_fluxo.verificarMudancaSetor(atendimento)) {
        m_notificacoes.notificarMudancaSetor(atendimento);
        m_auditoria.registrarDecisao("Atendimento #" + std::to_string(atendimentoId) +
                                     " sinalizado para mudanca de setor",
                                     "Prioridade 4 ou 5 exige avaliação de transferência");
    }
}

void SistemaHospitalar::moverParaFila(Atendimento* atendimento, int novoSetorId) {
    FilaAtendimento* filaAtual = atendimento->getFila();
    if (filaAtual != nullptr) {
        filaAtual->removerAtendimento(atendimento);
        atendimento->setFila(nullptr);
    }
    if (atendimento->getStatus() == StatusAtendimento::EM_ESPERA) {
        FilaAtendimento* novaFila = filaDoSetor(novoSetorId);
        novaFila->adicionarAtendimento(atendimento);
        atendimento->setFila(novaFila);
    }
    m_setorDoAtendimento[atendimento->getId()] = novoSetorId;
}

Setor* SistemaHospitalar::transferirSetor(Usuario* autor, int atendimentoId, int novoSetorId) {
    exigirAtendenteOuProfissional(autor);
    Atendimento* atendimento = buscarAtendimento(atendimentoId);
    if (atendimento->getStatus() == StatusAtendimento::FINALIZADO) {
        throw std::invalid_argument("Não é possível transferir um atendimento finalizado.");
    }
    Setor* atual = setorDoAtendimento(atendimento);
    Setor* destino = escolherSetor(atendimento, novoSetorId);
    if (destino == atual) {
        throw std::invalid_argument("O atendimento já está no setor " + destino->getNome() + ".");
    }

    moverParaFila(atendimento, destino->getId());
    m_notificacoes.notificarMudancaSetor(atendimento);
    registrar(autor, "Transferiu o atendimento #" + std::to_string(atendimentoId) + " de " +
                     (atual ? atual->getNome() : std::string("-")) + " para " + destino->getNome(),
              novoSetorId > 0 ? "Transferência manual" : "Setor recomendado pelo GerenciadorFluxo");
    return destino;
}

void SistemaHospitalar::cancelarAtendimento(Usuario* autor, int atendimentoId) {
    exigirAtendente(autor);
    Atendimento* atendimento = buscarAtendimento(atendimentoId);
    if (atendimento->getStatus() != StatusAtendimento::EM_ESPERA) {
        throw std::invalid_argument("Só é possível registrar desistência de quem ainda está na fila.");
    }
    atendimento->getFila()->removerAtendimento(atendimento);
    atendimento->setFila(nullptr);
    atendimento->atualizarStatus(StatusAtendimento::FINALIZADO);
    m_atendimentosCancelados.insert(atendimentoId);
    registrar(autor, "Registrou desistência no atendimento #" + std::to_string(atendimentoId),
              "Paciente removido da fila");
}

void SistemaHospitalar::adicionarProcedimento(Usuario* autor, int atendimentoId,
                                              const std::string& nome, const std::string& descricao,
                                              const std::string& tipo, int duracaoMin) {
    exigirProfissional(autor);
    Atendimento* atendimento = buscarAtendimento(atendimentoId);
    if (atendimento->getStatus() == StatusAtendimento::FINALIZADO) {
        throw std::invalid_argument("Não é possível adicionar procedimentos a um atendimento finalizado.");
    }
    validarTexto(nome, "nome do procedimento");
    validarTexto(tipo, "tipo do procedimento");
    if (duracaoMin <= 0) {
        throw std::invalid_argument("Informe a duracao do procedimento em minutos.");
    }

    auto* profissional = dynamic_cast<ProfissionalSaude*>(autor);
    Procedimento procedimento(m_proximoIdProcedimento++, nome, descricao, tipo, duracaoMin, profissional);
    procedimento.setData(dataHoraAtual());
    atendimento->adicionarProcedimento(procedimento);
    atendimento->adicionarProfissional(profissional);
    registrar(autor, "Solicitou " + tipo + " \"" + nome + "\" no atendimento #" + std::to_string(atendimentoId), "");
}

void SistemaHospitalar::executarProcedimentos(Usuario* autor, int atendimentoId) {
    exigirProfissional(autor);
    Atendimento* atendimento = buscarAtendimento(atendimentoId);
    if (atendimento->getStatus() != StatusAtendimento::EM_ATENDIMENTO) {
        throw std::invalid_argument("Inicie o atendimento antes de realizar procedimentos.");
    }
    if (!atendimento->verificarPendencias()) {
        throw std::invalid_argument("Não há procedimentos pendentes neste atendimento.");
    }
    atendimento->adicionarProfissional(dynamic_cast<ProfissionalSaude*>(autor));
    atendimento->executarProcedimentos();
    registrar(autor, "Realizou os procedimentos pendentes do atendimento #" + std::to_string(atendimentoId), "");
}

void SistemaHospitalar::finalizarAtendimento(Usuario* autor, int atendimentoId) {
    exigirProfissional(autor);
    Atendimento* atendimento = buscarAtendimento(atendimentoId);
    if (atendimento->getStatus() == StatusAtendimento::EM_ESPERA) {
        throw std::invalid_argument("O paciente ainda está na fila.");
    }
    if (atendimento->getStatus() == StatusAtendimento::FINALIZADO) {
        throw std::invalid_argument("Este atendimento já foi finalizado.");
    }
    // ProfissionalSaude::finalizarAtendimento só aceita quem está na equipe e sem pendências
    auto* profissional = dynamic_cast<ProfissionalSaude*>(autor);
    if (!profissional->finalizarAtendimento(atendimento)) {
        const auto& equipe = atendimento->getEquipeResponsavel();
        if (std::find(equipe.begin(), equipe.end(), profissional) == equipe.end()) {
            throw std::domain_error("Só quem faz parte da equipe deste atendimento pode finalizá-lo.");
        }
        throw std::invalid_argument("Ainda há procedimentos pendentes. Realize-os antes de finalizar.");
    }
    registrar(autor, "Finalizou o atendimento #" + std::to_string(atendimentoId),
              "Atendimento só finaliza sem pendências");
    if (atendimento->getPaciente() != nullptr) {
        m_notificacoes.enviarNotificacao(atendimento->getPaciente(),
            atendimento->getPaciente()->getNome() + ", seu atendimento foi finalizado. "
            "Receitas e orientações já estão disponíveis na sua área.");
    }
}


// ================================================================ Receitas

Medicamento* SistemaHospitalar::cadastrarMedicamento(Usuario* autor, const std::string& nome,
                                                     const std::string& descricao) {
    exigirProfissionalOuAdministrador(autor);
    validarTexto(nome, "nome do medicamento");
    for (const auto& m : m_medicamentos) {
        if (m->getNome() == nome) {
            throw std::invalid_argument("O medicamento " + nome + " já está cadastrado.");
        }
    }
    m_medicamentos.push_back(std::make_unique<Medicamento>(m_proximoIdMedicamento++, nome, descricao));
    registrar(autor, "Cadastrou o medicamento " + nome, "");
    return m_medicamentos.back().get();
}

const ReceitaMedica& SistemaHospitalar::emitirReceita(Usuario* autor, int atendimentoId,
                                                      const std::string& observacoes,
                                                      const std::vector<ItemPrescricao>& itens) {
    exigirProfissional(autor);
    Atendimento* atendimento = buscarAtendimento(atendimentoId);
    Paciente* paciente = atendimento->getPaciente();
    if (paciente == nullptr || foiCancelado(atendimento)) {
        throw std::invalid_argument("Este atendimento não permite emitir receita.");
    }
    if (atendimento->getStatus() == StatusAtendimento::EM_ESPERA) {
        throw std::invalid_argument("O paciente ainda não foi atendido.");
    }
    if (itens.empty()) {
        throw std::invalid_argument("Adicione pelo menos um medicamento a receita.");
    }

    auto* medico = dynamic_cast<ProfissionalSaude*>(autor);
    if (!ehMedico(medico)) {
        throw std::domain_error("Apenas médicos (registro CRM) podem emitir receitas.");
    }
    ReceitaMedica receita(m_proximoIdReceita, dataHoraAtual(), paciente, medico);
    for (const ItemPrescricao& item : itens) {
        Medicamento* medicamento = buscarMedicamento(item.medicamentoId);
        validarTexto(item.dosagem, "dosagem de " + medicamento->getNome());
        validarTexto(item.descricaoUso, "modo de uso de " + medicamento->getNome());
        if (!receita.adicionarMedicamento(medicamento, item.dosagem, item.quantidade, item.descricaoUso)) {
            throw std::invalid_argument("Quantidade inválida para " + medicamento->getNome() + ".");
        }
    }
    receita.setObservacoes(observacoes);
    receita.emitir();

    paciente->adicionarReceita(receita);
    m_atendimentoDaReceita[m_proximoIdReceita] = atendimentoId;
    m_proximoIdReceita++;
    registrar(autor, "Emitiu a receita #" + std::to_string(receita.getId()) + " para " + paciente->getNome(),
              "Receita vinculada ao atendimento #" + std::to_string(atendimentoId));
    return paciente->getReceitas().back();
}


// ================================================================ Relatórios

std::string SistemaHospitalar::gerarRelatorio(Usuario* autor, const std::string& tipo) {
    exigirFuncionario(autor);
    if (tipo == "ocupacao") {
        return m_relatorio.gerarRelatorioOcupacao(m_hospital->getSetores(), &m_fluxo);
    }
    if (tipo == "filas") {
        std::vector<FilaAtendimento*> filas;
        std::string legenda;
        for (Setor* setor : m_hospital->getSetores()) {
            filas.push_back(filaDoSetor(setor->getId()));
            legenda += "Fila #" + std::to_string(filas.size()) + " = " + setor->getNome() + "\n";
        }
        return m_relatorio.gerarRelatorioFilas(filas, &m_fluxo) + "\nLegenda:\n" + legenda;
    }
    throw std::invalid_argument("Tipo de relatório desconhecido: " + tipo);
}

std::string SistemaHospitalar::exportarRelatorio(Usuario* autor, const std::string& tipo) {
    gerarRelatorio(autor, tipo);

    std::error_code erro;
    std::filesystem::create_directories(PASTA_RELATORIOS, erro);

    std::string instante = dataHoraAtual();
    for (char& c : instante) {
        if (c == ' ' || c == ':') c = '-';
    }
    std::string caminho = std::string(PASTA_RELATORIOS) + "/relatorio_" + tipo + "_" + instante + ".txt";
    if (!m_relatorio.exportar(caminho)) {
        throw std::runtime_error("Não foi possível gravar o arquivo " + caminho + ".");
    }
    registrar(autor, "Exportou o relatório de " + tipo + " para " + caminho, "");
    return caminho;
}


// ================================================================ Demonstração

void SistemaHospitalar::carregarDadosDemonstracao() {
    // O primeiro administrador e criado direto: ainda não há ninguém para cadastrá-lo
    m_funcionarios.push_back(std::make_unique<Administrador>(
        m_proximoIdUsuario++, "Marina Duarte", "312.456.789-01", 46, gerarMatricula()));
    Usuario* admin = m_funcionarios.back().get();

    Setor* ps = criarSetor(admin, "Pronto-Socorro", "Emergência e classificação de risco",
                           NivelComplexidade::MEDIA, 6);
    Setor* clinica = criarSetor(admin, "Clínica Médica", "Internação adulta e consultas",
                                NivelComplexidade::BAIXA, 8);
    Setor* uti = criarSetor(admin, "UTI Adulto", "Terapia intensiva", NivelComplexidade::ALTA, 4);
    Setor* pediatria = criarSetor(admin, "Pediatria", "Atendimento de 0 a 17 anos",
                                  NivelComplexidade::MEDIA, 5);

    Especialidade* emergencia = adicionarEspecialidade(admin, ps->getId(), "Clínica de emergência", "Primeiro atendimento");
    Especialidade* cardiologia = adicionarEspecialidade(admin, clinica->getId(), "Cardiologia", "Doenças do coração");
    adicionarEspecialidade(admin, clinica->getId(), "Clínica geral", "Adultos");
    Especialidade* intensiva = adicionarEspecialidade(admin, uti->getId(), "Medicina intensiva", "Pacientes críticos");
    Especialidade* pediatra = adicionarEspecialidade(admin, pediatria->getId(), "Pediatria geral", "Crianças");

    adicionarEquipamento(admin, ps->getId(), "Desfibrilador", "Bifásico, com pás adulto e infantil");
    adicionarEquipamento(admin, ps->getId(), "Monitor multiparamétrico", "ECG, SpO2 e pressão");
    RecursoHospitalar* eletro = adicionarEquipamento(admin, clinica->getId(), "Eletrocardiógrafo", "12 derivações");
    RecursoHospitalar* ventilador1 = adicionarEquipamento(admin, uti->getId(), "Ventilador mecânico 1", "Adulto");
    adicionarEquipamento(admin, uti->getId(), "Ventilador mecânico 2", "Adulto");
    adicionarEquipamento(admin, pediatria->getId(), "Nebulizador", "Uso infantil");
    adicionarMaterial(admin, ps->getId(), "Soro fisiológico 0,9%", "Bolsa de 500 ml", "bolsas", 40);
    adicionarMaterial(admin, ps->getId(), "Luvas de procedimento", "Tamanho M", "pares", 200);
    adicionarMaterial(admin, uti->getId(), "Cateter venoso central", "Duplo lúmen", "unidades", 12);
    adicionarMaterial(admin, pediatria->getId(), "Seringa 5 ml", "Descartável", "unidades", 150);

    Atendente* rafaela = cadastrarAtendente(admin, "Rafaela Costa", "401.223.554-10", 29, ps->getId());
    cadastrarAtendente(admin, "Tiago Moreira", "522.871.330-27", 34, clinica->getId());
    ProfissionalSaude* henrique = cadastrarProfissional(admin, "Henrique Alves", "118.903.442-55", 41,
                                                        "CRM-MG 45821", ps->getId(), emergencia->getId());
    ProfissionalSaude* beatriz = cadastrarProfissional(admin, "Beatriz Lima", "205.664.018-93", 38,
                                                       "CRM-MG 51230", clinica->getId(), cardiologia->getId());
    ProfissionalSaude* paulo = cadastrarProfissional(admin, "Paulo Souza", "347.120.986-04", 33,
                                                     "COREN-MG 228741", uti->getId(), intensiva->getId());
    cadastrarProfissional(admin, "Camila Rocha", "633.508.271-46", 36,
                          "CRM-MG 60117", pediatria->getId(), pediatra->getId());

    const char* medicamentos[][2] = {
        {"Dipirona", "Analgésico e antitérmico"},
        {"Paracetamol", "Analgésico e antitérmico"},
        {"Amoxicilina", "Antibiótico"},
        {"Losartana", "Anti-hipertensivo"},
        {"Omeprazol", "Protetor gástrico"},
        {"Ibuprofeno", "Anti-inflamatorio"},
    };
    for (const auto& m : medicamentos) {
        cadastrarMedicamento(admin, m[0], m[1]);
    }

    Paciente* pedro = cadastrarPaciente(rafaela, "Pedro Santos", "708.214.559-30", 45);
    Paciente* maria = cadastrarPaciente(rafaela, "Maria Oliveira", "129.874.663-08", 67);
    Paciente* joao = cadastrarPaciente(rafaela, "João Pereira", "254.198.731-62", 54);
    Paciente* lucas = cadastrarPaciente(rafaela, "Lucas Fernandes", "381.002.947-15", 23);
    Paciente* fernanda = cadastrarPaciente(rafaela, "Fernanda Ribeiro", "467.330.812-79", 35);
    Paciente* ana = cadastrarPaciente(rafaela, "Ana Souza", "590.611.248-84", 8);
    Paciente* carlos = cadastrarPaciente(rafaela, "Carlos Mendes", "613.745.120-51", 71);
    Paciente* helena = cadastrarPaciente(rafaela, "Helena Martins", "742.358.096-23", 82);
    cadastrarAcompanhante(rafaela, ana->getId(), "Juliana Souza", "815.437.602-66", 34, "Mãe");

    // Pedro: atendimento já concluído, com receita
    Atendimento* aPedro = abrirAtendimento(rafaela, pedro->getId(), clinica->getId(), 2, 30);
    chamarProximo(rafaela, clinica->getId());
    assumirAtendimento(beatriz, aPedro->getId());
    adicionarProcedimento(beatriz, aPedro->getId(), "Consulta cardiológica", "Avaliação de dor torácica leve",
                          "Consulta", 30);
    adicionarProcedimento(beatriz, aPedro->getId(), "Eletrocardiograma", "Repouso, 12 derivações", "Exame", 15);
    operarEquipamento(beatriz, eletro->getId(), "reservar");
    executarProcedimentos(beatriz, aPedro->getId());
    operarEquipamento(beatriz, eletro->getId(), "liberar");
    emitirReceita(beatriz, aPedro->getId(), "Retornar em 30 dias com exames de sangue.",
                  {{4, "50 mg", 30, "1 comprimido pela manhã"},
                   {5, "20 mg", 14, "1 cápsula em jejum por 14 dias"}});
    finalizarAtendimento(beatriz, aPedro->getId());

    // Helena: emergência já em atendimento e internada na UTI
    Atendimento* aHelena = abrirAtendimento(rafaela, helena->getId(), uti->getId(), 5, 60);
    chamarProximo(rafaela, uti->getId());
    assumirAtendimento(paulo, aHelena->getId());
    adicionarProcedimento(paulo, aHelena->getId(), "Gasometria arterial", "Controle respiratório", "Exame", 20);
    alocarLeito(paulo, uti->getLeitos()[0]->getId(), helena->getId());
    operarEquipamento(paulo, ventilador1->getId(), "reservar");

    // Fila do Pronto-Socorro (fica ordenada por prioridade)
    abrirAtendimento(rafaela, lucas->getId(), ps->getId(), 2, 15);
    abrirAtendimento(rafaela, fernanda->getId(), ps->getId(), 1, 10);
    Atendimento* aJoao = abrirAtendimento(rafaela, joao->getId(), ps->getId(), 3, 20);
    abrirAtendimento(rafaela, maria->getId(), ps->getId(), 4, 25);
    chamarProximo(rafaela, ps->getId());   // Maria e chamada primeiro (prioridade 4)
    Atendimento* aMaria = maria->getAtendimentoAtual();
    assumirAtendimento(henrique, aMaria->getId());
    adicionarProcedimento(henrique, aMaria->getId(), "Hemograma completo", "Suspeita de infecção", "Exame", 30);
    (void)aJoao;

    abrirAtendimento(rafaela, ana->getId(), pediatria->getId(), 3, 30);
    abrirAtendimento(rafaela, carlos->getId(), clinica->getId(), 2, 30);

    bloquearLeito(admin, clinica->getLeitos()[7]->getId());
}


// ================================================================ Banco de dados (Repositorio)
//
// Tudo passa pelo Repositorio do grupo: as gravações pelos métodos cadastrar..., a leitura
// pelo Repositorio::consultar. Depois de cada alteração feita pela interface, o estado inteiro
// é regravado numa transação; assim o banco nunca fica pela metade.
//
// Os IDs são gerados pelo banco. Setores, leitos, atendimentos, receitas etc. voltam com o ID
// do banco; os usuários ficam em tabelas separadas (cada uma com seus IDs), então ao carregar
// eles recebem IDs novos, únicos entre todos. O login é pelo CPF, então isso não muda nada
// para quem usa. A matrícula fica na coluna login; a entrada é sem senha, então senhaHash fica vazio.

namespace {

// Ordem para apagar: primeiro quem aponta para outras tabelas
const char* const TABELAS_DO_BANCO[] = {
    "ItemFila", "FilaAtendimento", "ItemReceita", "ReceitaMedica", "Procedimento",
    "AtendimentoProfissional", "Atendimento", "Leito", "SetorRecurso", "Equipamento",
    "Material", "RecursoHospitalar", "SetorEspecialidade", "Acompanhante", "Medico",
    "Enfermeiro", "ProfissionalSaude", "Atendente", "Administrador", "Paciente",
    "Especialidade", "Setor", "Hospital", "Medicamento",
};

using Linha = Repositorio::LinhaConsulta;

std::string campo(const Linha& linha, size_t i) {
    return i < linha.size() && linha[i].has_value() ? *linha[i] : "";
}

int campoInt(const Linha& linha, size_t i, int padrao = 0) {
    std::string valor = campo(linha, i);
    if (valor.empty()) return padrao;
    try { return std::stoi(valor); } catch (...) { return padrao; }
}

double campoReal(const Linha& linha, size_t i) {
    std::string valor = campo(linha, i);
    if (valor.empty()) return 0.0;
    try { return std::stod(valor); } catch (...) { return 0.0; }
}

int exigirId(int id, const std::string& oque) {
    if (id < 0) throw std::runtime_error("O banco recusou " + oque + ".");
    return id;
}

void exigir(bool ok, const std::string& oque) {
    if (!ok) throw std::runtime_error("O banco recusou " + oque + ".");
}

std::optional<int> opcional(const std::map<int, int>& mapa, int chave) {
    auto it = mapa.find(chave);
    if (it == mapa.end()) return std::nullopt;
    return it->second;
}

} // namespace

bool SistemaHospitalar::temBanco() const { return m_banco != nullptr; }
const std::string& SistemaHospitalar::getErroBanco() const { return m_erroBanco; }
const std::string& SistemaHospitalar::getUltimoSalvamento() const { return m_ultimoSalvamento; }

bool SistemaHospitalar::usarBanco(const std::string& caminho) {
    m_banco = std::make_unique<Repositorio>(caminho);
    // O construtor do Repositorio lança std::runtime_error se não conseguir abrir o banco
    auto teste = m_banco->consultar("SELECT COUNT(*) FROM Hospital");
    if (!teste.has_value()) {
        m_banco.reset();
        throw std::runtime_error("Não foi possível abrir o banco de dados " + caminho + ".");
    }
    if (campoInt(teste->front(), 0) > 0) {
        carregarDoBanco();
        return true;
    }
    carregarDadosDemonstracao();
    if (!salvarNoBanco()) {
        throw std::runtime_error("Não foi possível gravar os dados de exemplo no banco: " + m_erroBanco);
    }
    return false;
}

bool SistemaHospitalar::salvarNoBanco() {
    if (!m_banco) return true;
    if (!m_banco->executarSQL("BEGIN TRANSACTION;")) {
        m_erroBanco = "Não foi possível iniciar a gravação no banco.";
        return false;
    }
    try {
        gravarTudoNoBanco();
        if (!m_banco->executarSQL("COMMIT;")) throw std::runtime_error("Não foi possível concluir a gravação.");
    } catch (const std::exception& e) {
        m_banco->executarSQL("ROLLBACK;");
        m_erroBanco = e.what();
        std::cerr << "[banco] " << e.what() << " (o banco ficou como estava)\n";
        return false;
    }
    m_erroBanco.clear();
    m_ultimoSalvamento = dataHoraAtual();
    return true;
}

void SistemaHospitalar::gravarTudoNoBanco() {
    Repositorio& r = *m_banco;
    for (const char* tabela : TABELAS_DO_BANCO) {
        exigir(r.executarSQL(std::string("DELETE FROM ") + tabela + ";"), std::string("a limpeza da tabela ") + tabela);
    }

    // ID no sistema -> ID gerado pelo banco
    std::map<int, int> setores, filas, especialidades, medicamentos, usuarios, profissionais, atendimentos;
    const std::string semSenha;   // entrada sem senha: a coluna senhaHash fica vazia

    int hospitalId = exigirId(r.cadastrarHospital(m_hospital->getNome(), m_hospital->getEndereco()), "o hospital");
    std::vector<std::pair<Especialidade*, int>> todasEspecialidades;
    std::vector<std::pair<RecursoHospitalar*, int>> todosRecursos;
    std::vector<std::pair<Leito*, int>> todosLeitos;
    for (Setor* setor : m_hospital->getSetores()) {
        int id = exigirId(r.cadastrarSetor(setor->getNome(), setor->getDescricao(), setor->getComplexidade(),
                                           setor->getCapacidade(), hospitalId), "o setor " + setor->getNome());
        setores[setor->getId()] = id;
        filas[setor->getId()] = exigirId(r.cadastrarFilaAtendimento(id), "a fila de " + setor->getNome());
        for (Especialidade* e : setor->getEspecialidades()) todasEspecialidades.emplace_back(e, setor->getId());
        for (RecursoHospitalar* rec : setor->consultarRecursos()) todosRecursos.emplace_back(rec, setor->getId());
        for (Leito* l : setor->getLeitos()) todosLeitos.emplace_back(l, setor->getId());
    }
    // Na ordem dos IDs, para o banco gerar os mesmos IDs que o sistema usa
    auto porId = [](const auto& a, const auto& b) { return a.first->getId() < b.first->getId(); };
    std::sort(todasEspecialidades.begin(), todasEspecialidades.end(), porId);
    std::sort(todosRecursos.begin(), todosRecursos.end(), porId);
    std::sort(todosLeitos.begin(), todosLeitos.end(), porId);

    for (auto& [e, setorId] : todasEspecialidades) {
        int id = exigirId(r.cadastrarEspecialidade(e->getNome(), e->getDescricao()), "a especialidade " + e->getNome());
        especialidades[e->getId()] = id;
        exigir(r.cadastrarSetorEspecialidade(setores[setorId], id), "a especialidade do setor");
    }
    for (auto& [recurso, setorId] : todosRecursos) {
        int id = exigirId(r.cadastrarRecursoHospitalar(recurso->getNome(), recurso->getDescricao()),
                          "o recurso " + recurso->getNome());
        if (auto* eq = dynamic_cast<Equipamento*>(recurso)) {
            exigir(r.cadastrarEquipamento(id, textoStatusEquipamento(eq->getStatus())), "o equipamento");
        } else if (auto* mat = dynamic_cast<Material*>(recurso)) {
            exigir(r.cadastrarMaterial(id, mat->getUnidadeMedida(), mat->getQuantidade()), "o material");
        }
        exigir(r.cadastrarSetorRecurso(setores[setorId], id), "o recurso do setor");
    }
    for (const auto& m : m_medicamentos) {
        medicamentos[m->getId()] = exigirId(r.cadastrarMedicamento(m->getNome(), m->getDescricao()),
                                            "o medicamento " + m->getNome());
    }

    for (const auto& f : m_funcionarios) {
        std::optional<int> setor = f->temSetor() ? opcional(setores, f->getSetorId()) : std::nullopt;
        int id;
        if (auto* p = dynamic_cast<ProfissionalSaude*>(f.get())) {
            std::optional<int> esp = p->temEspecialidade() ? opcional(especialidades, p->getEspecialidadeId())
                                                           : std::nullopt;
            id = exigirId(r.cadastrarProfissionalSaude(p->getNome(), p->getCpf(), "", p->getIdade(), "", "",
                                                       p->getMatricula(), semSenha, true, "",
                                                       p->getRegistro(), esp, setor),
                          "o profissional " + p->getNome());
            exigir(ehMedico(p) ? r.cadastrarMedico(id) : r.cadastrarEnfermeiro(id), "o cargo de " + p->getNome());
            profissionais[p->getId()] = id;
        } else if (dynamic_cast<Administrador*>(f.get()) != nullptr) {
            id = exigirId(r.cadastrarAdministrador(f->getNome(), f->getCpf(), "", f->getIdade(), "", "",
                                                   f->getMatricula(), semSenha, true, "", setor),
                          "o administrador " + f->getNome());
        } else {
            id = exigirId(r.cadastrarAtendente(f->getNome(), f->getCpf(), "", f->getIdade(), "", "",
                                               f->getMatricula(), semSenha, true, "", setor),
                          "o atendente " + f->getNome());
        }
        usuarios[f->getId()] = id;
    }
    for (const auto& p : m_pacientes) {
        usuarios[p->getId()] = exigirId(r.cadastrarPaciente(p->getNome(), p->getCpf(), "", p->getIdade(), "", "",
                                                            "", semSenha, true,
                                                            static_cast<int>(p->getPrioridade())),
                                        "o paciente " + p->getNome());
    }
    for (const auto& a : m_acompanhantes) {
        std::optional<int> paciente = a->getPaciente() ? opcional(usuarios, a->getPaciente()->getId()) : std::nullopt;
        usuarios[a->getId()] = exigirId(r.cadastrarAcompanhante(a->getNome(), a->getCpf(), "", a->getIdade(),
                                                                "", "", "",
                                                                semSenha, true, a->getParentesco(),
                                                                paciente, true),
                                        "o acompanhante " + a->getNome());
    }

    for (auto& [leito, setorId] : todosLeitos) {
        // Paciente fictício da simulação não é gravado: no banco o leito fica livre
        std::optional<int> paciente;
        std::string status = textoStatusLeito(leito->getStatus());
        if (leito->getPaciente() != nullptr) {
            paciente = opcional(usuarios, leito->getPaciente()->getId());
            bool cadastrado = std::any_of(m_pacientes.begin(), m_pacientes.end(),
                                          [leito](const auto& p) { return p.get() == leito->getPaciente(); });
            if (!cadastrado) {
                paciente.reset();
                status = textoStatusLeito(StatusLeito::DISPONIVEL);
            }
        }
        exigirId(r.cadastrarLeito(status, paciente, setores[setorId]), "um leito");
    }

    for (const auto& a : m_atendimentos) {
        auto setor = m_setorDoAtendimento.find(a->getId());
        if (setor == m_setorDoAtendimento.end() || !setores.count(setor->second)) {
            // Repositorio::cadastrarAtendimento exige um setor (int); atendimentos de um setor já
            // removido não podem ser gravados (pendência do Repositorio)
            std::cerr << "[banco] Atendimento #" << a->getId() << " sem setor: não gravado.\n";
            continue;
        }
        std::string status = foiCancelado(a.get()) ? "CANCELADO" : textoStatus(a->getStatus());
        int id = exigirId(r.cadastrarAtendimento(a->getData(), status, a->getPrioridade(), a->getTempoEstimadoMin(),
                                                 usuarios[a->getPaciente()->getId()], setores[setor->second]),
                          "o atendimento #" + std::to_string(a->getId()));
        atendimentos[a->getId()] = id;
        for (ProfissionalSaude* p : a->getEquipeResponsavel()) {
            exigir(r.cadastrarAtendimentoProfissional(id, profissionais[p->getId()]), "a equipe do atendimento");
        }
        for (const Procedimento& proc : a->getProcedimentos()) {
            std::optional<int> responsavel = proc.getResponsavel()
                ? opcional(profissionais, proc.getResponsavel()->getId()) : std::nullopt;
            exigirId(r.cadastrarProcedimento(proc.getNome(), proc.getDescricao(), proc.getTipo(), proc.getDuracaoMin(),
                                             proc.getData(), proc.foiExecutado(), id, responsavel),
                     "o procedimento " + proc.getNome());
        }
    }

    for (Setor* setor : m_hospital->getSetores()) {
        const auto& itens = filaDoSetor(setor->getId())->getFila();
        int posicao = 1;
        for (Atendimento* a : itens) {
            if (!atendimentos.count(a->getId())) continue;
            exigir(r.cadastrarItemFila(filas[setor->getId()], atendimentos[a->getId()], posicao++),
                   "a fila de " + setor->getNome());
        }
    }

    for (const auto& p : m_pacientes) {
        for (const ReceitaMedica& receita : p->getReceitas()) {
            if (receita.getMedico() == nullptr || !profissionais.count(receita.getMedico()->getId())) continue;
            auto atendimento = m_atendimentoDaReceita.find(receita.getId());
            std::optional<int> atendimentoId = atendimento == m_atendimentoDaReceita.end()
                ? std::nullopt : opcional(atendimentos, atendimento->second);
            int id = exigirId(r.cadastrarReceitaMedica(receita.getData(), receita.getObservacoes(), receita.foiEmitida(),
                                                       usuarios[p->getId()], profissionais[receita.getMedico()->getId()],
                                                       atendimentoId),
                              "a receita #" + std::to_string(receita.getId()));
            for (const ItemReceita& item : receita.getItens()) {
                exigirId(r.cadastrarItemReceita(item.getDosagem(), item.getQuantidade(), item.getDescricaoUso(), id,
                                                medicamentos[item.getMedicamento()->getId()]), "um item da receita");
            }
        }
    }
}

void SistemaHospitalar::carregarDoBanco() {
    Repositorio& r = *m_banco;
    auto ler = [&r](const std::string& sql) {
        auto resultado = r.consultar(sql);
        if (!resultado.has_value()) throw std::runtime_error("Erro ao ler o banco: " + sql);
        return *resultado;
    };
    // Procedimento::executar e outros métodos do grupo escrevem no terminal; ao carregar, não interessa
    std::ostringstream descarte;
    std::streambuf* saidaOriginal = std::cout.rdbuf(descarte.rdbuf());
    struct Restaurar { std::streambuf* original; ~Restaurar() { std::cout.rdbuf(original); } } restaurar{saidaOriginal};

    Linha hospital = ler("SELECT nome, endereco FROM Hospital ORDER BY id LIMIT 1").front();
    m_hospital = std::make_unique<Hospital>(campo(hospital, 0), campo(hospital, 1));

    std::map<int, Setor*> setores;
    std::map<int, Especialidade*> especialidades;
    int maiorSetor = 0, maiorLeito = 0, maiorRecurso = 0, maiorEsp = 0;
    for (const Linha& l : ler("SELECT id, nome, descricao, complexidade FROM Setor ORDER BY id")) {
        int id = campoInt(l, 0);
        auto complexidade = static_cast<NivelComplexidade>(std::clamp(campoInt(l, 3, 2), 1, 3));
        Setor* setor = new Setor(id, campo(l, 1), campo(l, 2), complexidade);
        m_hospital->adicionarSetor(setor);
        m_filas[id] = std::make_unique<FilaAtendimento>();
        setores[id] = setor;
        maiorSetor = std::max(maiorSetor, id);
    }
    for (const Linha& l : ler("SELECT e.id, e.nome, e.descricao, se.setor_id FROM Especialidade e "
                              "JOIN SetorEspecialidade se ON se.especialidade_id = e.id ORDER BY e.id")) {
        auto setor = setores.find(campoInt(l, 3));
        if (setor == setores.end()) continue;
        auto* e = new Especialidade(campoInt(l, 0), campo(l, 1), campo(l, 2));
        setor->second->adicionarEspecialidade(e);
        especialidades[e->getId()] = e;
        maiorEsp = std::max(maiorEsp, e->getId());
    }
    for (const Linha& l : ler("SELECT r.id, r.nome, r.descricao, sr.setor_id, e.status, m.unidadeMedida, "
                              "m.quantidade, m.id FROM RecursoHospitalar r "
                              "JOIN SetorRecurso sr ON sr.recurso_id = r.id "
                              "LEFT JOIN Equipamento e ON e.id = r.id LEFT JOIN Material m ON m.id = r.id "
                              "ORDER BY r.id")) {
        auto setor = setores.find(campoInt(l, 3));
        if (setor == setores.end()) continue;
        int id = campoInt(l, 0);
        if (!campo(l, 7).empty()) {
            setor->second->adicionarRecurso(new Material(id, campo(l, 1), campo(l, 2), campo(l, 5), campoReal(l, 6)));
        } else {
            auto* eq = new Equipamento(id, campo(l, 1), campo(l, 2));
            if (campo(l, 4) == "EM_USO") eq->reservar();
            if (campo(l, 4) == "EM_MANUTENCAO") eq->iniciarManutencao();
            setor->second->adicionarRecurso(eq);
        }
        maiorRecurso = std::max(maiorRecurso, id);
    }

    std::map<int, Medicamento*> medicamentos;
    int maiorMedicamento = 0;
    for (const Linha& l : ler("SELECT id, nome, descricao FROM Medicamento ORDER BY id")) {
        int id = campoInt(l, 0);
        m_medicamentos.push_back(std::make_unique<Medicamento>(id, campo(l, 1), campo(l, 2)));
        medicamentos[id] = m_medicamentos.back().get();
        maiorMedicamento = std::max(maiorMedicamento, id);
    }

    // Funcionários em ordem de matrícula (coluna login), que é a ordem de cadastro
    struct Registro { std::string tabela; Linha linha; };
    std::vector<Registro> funcionarios;
    const std::string colunas = "id, nome, cpf, idade, login, senhaHash, setor_id";
    for (const char* tabela : {"Administrador", "Atendente"}) {
        for (Linha& l : ler("SELECT " + colunas + ", NULL, NULL FROM " + tabela + " WHERE ativo = 1")) {
            funcionarios.push_back({tabela, std::move(l)});
        }
    }
    for (Linha& l : ler("SELECT " + colunas + ", registroProfissional, especialidade_id FROM ProfissionalSaude "
                        "WHERE ativo = 1")) {
        funcionarios.push_back({"ProfissionalSaude", std::move(l)});
    }
    std::sort(funcionarios.begin(), funcionarios.end(),
              [](const Registro& a, const Registro& b) { return campo(a.linha, 4) < campo(b.linha, 4); });

    std::map<int, ProfissionalSaude*> profissionais;   // ID no banco -> objeto
    for (const Registro& f : funcionarios) {
        const Linha& l = f.linha;
        int id = m_proximoIdUsuario++;
        std::unique_ptr<Funcionario> objeto;
        if (f.tabela == "ProfissionalSaude") {
            auto esp = especialidades.find(campoInt(l, 8, -1));
            auto p = std::make_unique<ProfissionalSaude>(id, campo(l, 1), campo(l, 2), campoInt(l, 3), campo(l, 4),
                                                         campo(l, 7), esp == especialidades.end() ? nullptr : esp->second);
            profissionais[campoInt(l, 0)] = p.get();
            objeto = std::move(p);
        } else if (f.tabela == "Administrador") {
            objeto = std::make_unique<Administrador>(id, campo(l, 1), campo(l, 2), campoInt(l, 3), campo(l, 4));
        } else {
            objeto = std::make_unique<Atendente>(id, campo(l, 1), campo(l, 2), campoInt(l, 3), campo(l, 4));
        }
        auto setor = setores.find(campoInt(l, 6, -1));
        objeto->setSetor(setor == setores.end() ? nullptr : setor->second);
        m_funcionarios.push_back(std::move(objeto));
    }

    std::map<int, Paciente*> pacientes;
    for (const Linha& l : ler("SELECT id, nome, cpf, idade, senhaHash, prioridade FROM Paciente "
                              "WHERE ativo = 1 ORDER BY id")) {
        int id = m_proximoIdUsuario++;
        auto p = std::make_unique<Paciente>(id, campo(l, 1), campo(l, 2), campoInt(l, 3));
        p->atualizarPrioridade(static_cast<Prioridade>(
            std::clamp(campoInt(l, 5, PRIORIDADE_MINIMA), PRIORIDADE_MINIMA, PRIORIDADE_MAXIMA)));
        pacientes[campoInt(l, 0)] = p.get();
        m_pacientes.push_back(std::move(p));
    }
    for (const Linha& l : ler("SELECT id, nome, cpf, idade, parentesco, paciente_id FROM Acompanhante "
                              "WHERE ativo = 1 ORDER BY id")) {
        int id = m_proximoIdUsuario++;
        auto a = std::make_unique<Acompanhante>(id, campo(l, 1), campo(l, 2), campoInt(l, 3), campo(l, 4));
        auto paciente = pacientes.find(campoInt(l, 5, -1));
        if (paciente != pacientes.end()) {
            a->setPaciente(paciente->second);
            paciente->second->setAcompanhante(a.get());
        }
        m_acompanhantes.push_back(std::move(a));
    }

    for (const Linha& l : ler("SELECT id, status, paciente_id, setor_id FROM Leito ORDER BY setor_id, id")) {
        auto setor = setores.find(campoInt(l, 3));
        if (setor == setores.end()) continue;
        auto* leito = new Leito(campoInt(l, 0));
        setor->second->adicionarLeito(leito);
        auto paciente = pacientes.find(campoInt(l, 2, -1));
        if (campo(l, 1) == "OCUPADO" && paciente != pacientes.end()) leito->alocarPaciente(paciente->second);
        if (campo(l, 1) == "BLOQUEADO") leito->bloquear();
        maiorLeito = std::max(maiorLeito, leito->getId());
    }

    std::map<int, std::vector<ProfissionalSaude*>> equipes;
    for (const Linha& l : ler("SELECT atendimento_id, profissional_id FROM AtendimentoProfissional ORDER BY rowid")) {
        auto p = profissionais.find(campoInt(l, 1));
        if (p != profissionais.end()) equipes[campoInt(l, 0)].push_back(p->second);
    }
    std::map<int, std::vector<Linha>> procedimentos;
    int maiorProcedimento = 0;
    for (Linha& l : ler("SELECT id, nome, descricao, tipo, duracaoMin, data, executado, atendimento_id, "
                        "profissional_id FROM Procedimento ORDER BY id")) {
        maiorProcedimento = std::max(maiorProcedimento, campoInt(l, 0));
        procedimentos[campoInt(l, 7)].push_back(std::move(l));
    }

    std::map<int, Atendimento*> atendimentos;
    int maiorAtendimento = 0;
    for (const Linha& l : ler("SELECT id, data, status, prioridade, tempoEstimadoMin, paciente_id, setor_id "
                              "FROM Atendimento ORDER BY id")) {
        auto paciente = pacientes.find(campoInt(l, 5));
        if (paciente == pacientes.end()) continue;
        int id = campoInt(l, 0);
        auto a = std::make_unique<Atendimento>(campoInt(l, 3, PRIORIDADE_MINIMA), campoReal(l, 4),
                                               std::to_string(paciente->second->getId()), id, campo(l, 1),
                                               paciente->second);
        for (ProfissionalSaude* p : equipes[id]) a->adicionarProfissional(p);
        for (const Linha& pl : procedimentos[id]) {
            auto responsavel = profissionais.find(campoInt(pl, 8, -1));
            Procedimento proc(campoInt(pl, 0), campo(pl, 1), campo(pl, 2), campo(pl, 3),
                              static_cast<int>(campoReal(pl, 4)),
                              responsavel == profissionais.end() ? nullptr : responsavel->second);
            proc.setData(campo(pl, 5));
            if (campoInt(pl, 6) == 1) proc.executar();
            a->adicionarProcedimento(proc);
        }
        std::string status = campo(l, 2);
        if (status == "EM_ATENDIMENTO") a->inicializar();
        if (status == "FINALIZADO" || status == "CANCELADO") a->atualizarStatus(StatusAtendimento::FINALIZADO);
        if (status == "CANCELADO") m_atendimentosCancelados.insert(id);
        if (setores.count(campoInt(l, 6, -1))) m_setorDoAtendimento[id] = campoInt(l, 6);

        paciente->second->adicionarAtendimento(a.get());
        atendimentos[id] = a.get();
        m_atendimentos.push_back(std::move(a));
        maiorAtendimento = std::max(maiorAtendimento, id);
    }

    for (const Linha& l : ler("SELECT f.setor_id, i.atendimento_id FROM ItemFila i "
                              "JOIN FilaAtendimento f ON f.id = i.fila_id ORDER BY f.setor_id, i.posicao")) {
        auto fila = m_filas.find(campoInt(l, 0));
        auto atendimento = atendimentos.find(campoInt(l, 1));
        if (fila == m_filas.end() || atendimento == atendimentos.end()) continue;
        fila->second->adicionarAtendimento(atendimento->second);
        atendimento->second->setFila(fila->second.get());
    }

    std::map<int, std::vector<Linha>> itens;
    for (Linha& l : ler("SELECT dosagem, quantidade, descricaoUso, receita_id, medicamento_id FROM ItemReceita "
                        "ORDER BY id")) {
        itens[campoInt(l, 3)].push_back(std::move(l));
    }
    int maiorReceita = 0;
    for (const Linha& l : ler("SELECT id, data, observacoes, emitida, paciente_id, medico_id, atendimento_id "
                              "FROM ReceitaMedica ORDER BY id")) {
        auto paciente = pacientes.find(campoInt(l, 4));
        if (paciente == pacientes.end()) continue;
        int id = campoInt(l, 0);
        auto medico = profissionais.find(campoInt(l, 5));
        ReceitaMedica receita(id, campo(l, 1), paciente->second, medico == profissionais.end() ? nullptr : medico->second);
        for (const Linha& il : itens[id]) {
            auto med = medicamentos.find(campoInt(il, 4));
            if (med != medicamentos.end()) {
                receita.adicionarMedicamento(med->second, campo(il, 0), campoInt(il, 1), campo(il, 2));
            }
        }
        receita.setObservacoes(campo(l, 2));
        if (campoInt(l, 3) == 1) receita.emitir();
        paciente->second->adicionarReceita(receita);
        if (atendimentos.count(campoInt(l, 6, -1))) m_atendimentoDaReceita[id] = campoInt(l, 6);
        maiorReceita = std::max(maiorReceita, id);
    }

    m_proximoIdSetor = maiorSetor + 1;
    m_proximoIdLeito = maiorLeito + 1;
    m_proximoIdRecurso = maiorRecurso + 1;
    m_proximoIdEspecialidade = maiorEsp + 1;
    m_proximoIdAtendimento = maiorAtendimento + 1;
    m_proximoIdProcedimento = maiorProcedimento + 1;
    m_proximoIdMedicamento = maiorMedicamento + 1;
    m_proximoIdReceita = maiorReceita + 1;
    m_auditoria.registrarDecisao("Dados carregados do banco", "Repositorio::consultar");
}
