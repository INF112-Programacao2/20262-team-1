#include "ApiHospital.h"

#include <filesystem>
#include <fstream>
#include <random>

#include "AcessoNegadoException.h"
#include "Equipamento.h"
#include "Especialidade.h"
#include "ItemReceita.h"
#include "Leito.h"
#include "Material.h"
#include "Procedimento.h"
#include "ProcessadorLote.h"
#include "RecursoHospitalar.h"
#include "Setor.h"
#include "SistemaHospitalar.h"

namespace {

using Sistema = SistemaHospitalar;   // textos de status e complexidade ficam no SistemaHospitalar

Json referencia(int id, const std::string& nome) {
    return Json::objeto().definir("id", id).definir("nome", nome);
}

Json jsonOk(const std::string& mensagem) {
    return Json::objeto().definir("mensagem", mensagem);
}

} // namespace


ApiHospital::ApiHospital(SistemaHospitalar& sistema) : m_sistema(sistema) {}

ApiHospital::~ApiHospital() = default;



// ================================================================ Infraestrutura

std::string ApiHospital::criarToken() const {
    static std::mt19937_64 gerador{std::random_device{}()};
    const char* hex = "0123456789abcdef";
    std::string token;
    for (int i = 0; i < 32; i++) {
        token += hex[gerador() % 16];
    }
    return token;
}

Usuario* ApiHospital::usuarioDaSessao(const RequisicaoHttp& requisicao) const {
    auto it = m_sessoes.find(requisicao.cabecalho("x-sessao"));
    if (it == m_sessoes.end()) {
        return nullptr;
    }
    try {
        return m_sistema.buscarUsuario(it->second);
    } catch (const std::out_of_range&) {
        return nullptr;
    }
}

RespostaHttp ApiHospital::respostaErro(int status, const std::string& mensagem) {
    RespostaHttp resposta;
    resposta.status = status;
    resposta.corpo = Json::objeto().definir("erro", mensagem).serializar();
    return resposta;
}

Json ApiHospital::corpoJson(const RequisicaoHttp& requisicao) {
    if (requisicao.corpo.empty()) {
        return Json::objeto();
    }
    return Json::ler(requisicao.corpo);
}

ServidorHttp::Tratador ApiHospital::protegida(Acao acao, int statusSucesso) {
    return [this, acao, statusSucesso](const RequisicaoHttp& requisicao) {
        Usuario* usuario = usuarioDaSessao(requisicao);
        if (usuario == nullptr) {
            return respostaErro(401, "Sua sessão expirou. Entre novamente.");
        }
        try {
            RespostaHttp resposta;
            resposta.status = statusSucesso;
            resposta.corpo = acao(requisicao, usuario).serializar();

            // Toda alteração feita pela interface é gravada no banco. A simulação não conta:
            // ela é desfeita ao encerrar e os pacientes fictícios não vão para o banco.
            bool alterou = requisicao.metodo != "GET" &&
                           requisicao.caminho.rfind("/api/simulacao", 0) != 0 &&
                           !(requisicao.metodo == "DELETE" && requisicao.caminho == "/api/sessao");
            if (alterou && !m_sistema.salvarNoBanco()) {
                return respostaErro(500, "A alteração foi feita, mas não foi salva no banco de dados: " +
                                             m_sistema.getErroBanco());
            }
            return resposta;
        } catch (const std::domain_error& e) {        // ação fora do perfil do usuário
            return respostaErro(403, e.what());
        } catch (const AcessoNegadoException& e) {    // lançada pelo ControleAcesso do grupo
            return respostaErro(403, e.what());
        } catch (const std::out_of_range& e) {        // paciente, setor, leito... inexistente
            return respostaErro(404, e.what());
        } catch (const std::invalid_argument& e) {    // dado inválido (inclui CSV e JSON mal formados)
            return respostaErro(400, e.what());
        } catch (const std::logic_error& e) {
            return respostaErro(400, e.what());
        } catch (const std::runtime_error& e) {       // ex.: arquivo de lote com linha errada
            return respostaErro(400, e.what());
        } catch (const std::exception& e) {
            return respostaErro(500, std::string("Erro interno: ") + e.what());
        }
    };
}


// ================================================================ Conversões

Json ApiHospital::jsonUsuario(Usuario* usuario) const {
    Json json = Json::objeto()
        .definir("id", usuario->getId())
        .definir("nome", usuario->getNome())
        .definir("cpf", usuario->getCpf())
        .definir("idade", usuario->getIdade())
        .definir("tipo", m_sistema.tipoUsuario(usuario));

    if (auto* funcionario = dynamic_cast<Funcionario*>(usuario)) {
        json.definir("cargo", funcionario->getCargo());
        json.definir("matricula", funcionario->getMatricula());
        json.definir("setor", funcionario->temSetor()
                                  ? referencia(funcionario->getSetorId(), funcionario->getSetorNome()) : Json());
    }
    if (auto* profissional = dynamic_cast<ProfissionalSaude*>(usuario)) {
        json.definir("registro", profissional->getRegistro());
        json.definir("medico", SistemaHospitalar::ehMedico(profissional));
        json.definir("especialidade", profissional->temEspecialidade()
                                          ? Json(profissional->getEspecialidadeNome()) : Json());
    }
    if (auto* acompanhante = dynamic_cast<Acompanhante*>(usuario)) {
        json.definir("parentesco", acompanhante->getParentesco());
        Paciente* p = acompanhante->getPaciente();
        json.definir("paciente", p ? referencia(p->getId(), p->getNome()) : Json());
    }
    return json;
}

Json ApiHospital::jsonFuncionario(Funcionario* funcionario) const {
    return jsonUsuario(funcionario);
}

Json ApiHospital::jsonPacienteResumo(Paciente* paciente) const {
    Atendimento* atual = paciente->getAtendimentoAtual();
    Leito* leito = m_sistema.leitoDoPaciente(paciente);
    Acompanhante* acompanhante = paciente->getAcompanhante();

    Json json = Json::objeto()
        .definir("id", paciente->getId())
        .definir("nome", paciente->getNome())
        .definir("cpf", paciente->getCpf())
        .definir("idade", paciente->getIdade())
        .definir("prioridade", static_cast<int>(paciente->getPrioridade()))
        .definir("totalAtendimentos", static_cast<int>(paciente->getAtendimentos().size()))
        .definir("totalReceitas", static_cast<int>(paciente->getReceitas().size()))
        .definir("atendimentoAtual", atual ? jsonAtendimento(atual) : Json())
        .definir("acompanhante", acompanhante
                     ? Json::objeto().definir("id", acompanhante->getId())
                                     .definir("nome", acompanhante->getNome())
                                     .definir("parentesco", acompanhante->getParentesco())
                     : Json());

    if (leito != nullptr) {
        LocalLeito local = m_sistema.buscarLeito(leito->getId());
        json.definir("leito", Json::objeto().definir("id", leito->getId())
                                            .definir("setor", local.setor->getNome()));
    } else {
        json.definir("leito", Json());
    }
    return json;
}

Json ApiHospital::jsonPacienteDetalhe(Paciente* paciente, bool somenteReceitasLiberadas) const {
    Json json = jsonPacienteResumo(paciente);

    Json historico = Json::lista();
    const auto& atendimentos = paciente->getAtendimentos();
    for (auto it = atendimentos.rbegin(); it != atendimentos.rend(); ++it) {
        historico.adicionar(jsonAtendimento(*it));
    }
    json.definir("atendimentos", historico);

    Json receitas = Json::lista();
    int ocultas = 0;
    for (const ReceitaMedica& receita : paciente->getReceitas()) {
        if (somenteReceitasLiberadas && !m_sistema.receitaLiberadaParaPaciente(receita.getId())) {
            ocultas++;
            continue;
        }
        receitas.adicionar(jsonReceita(receita));
    }
    json.definir("receitas", receitas);
    json.definir("receitasAguardandoAlta", ocultas);
    return json;
}

Json ApiHospital::jsonAtendimento(Atendimento* atendimento) const {
    Setor* setor = m_sistema.setorDoAtendimento(atendimento);
    Paciente* paciente = atendimento->getPaciente();
    bool cancelado = m_sistema.foiCancelado(atendimento);

    Json equipe = Json::lista();
    for (ProfissionalSaude* p : atendimento->getEquipeResponsavel()) {
        equipe.adicionar(Json::objeto()
            .definir("id", p->getId())
            .definir("nome", p->getNome())
            .definir("registro", p->getRegistro())
            .definir("medico", SistemaHospitalar::ehMedico(p))
            .definir("especialidade", p->temEspecialidade() ? Json(p->getEspecialidadeNome()) : Json()));
    }

    Json procedimentos = Json::lista();
    for (const Procedimento& proc : atendimento->getProcedimentos()) {
        ProfissionalSaude* responsavel = proc.getResponsavel();
        procedimentos.adicionar(Json::objeto()
            .definir("id", proc.getId())
            .definir("nome", proc.getNome())
            .definir("descricao", proc.getDescricao())
            .definir("tipo", proc.getTipo())
            .definir("duracaoMin", proc.getDuracaoMin())
            .definir("data", proc.getData())
            .definir("executado", proc.foiExecutado())
            .definir("responsavel", responsavel ? Json(responsavel->getNome()) : Json()));
    }

    FilaAtendimento* fila = atendimento->getFila();
    return Json::objeto()
        .definir("id", atendimento->getId())
        .definir("data", atendimento->getData())
        .definir("status", cancelado ? "CANCELADO" : Sistema::textoStatus(atendimento->getStatus()))
        .definir("prioridade", atendimento->getPrioridade())
        .definir("tempoEstimadoMin", atendimento->getTempoEstimadoMin())
        .definir("paciente", paciente ? Json::objeto().definir("id", paciente->getId())
                                                      .definir("nome", paciente->getNome())
                                                      .definir("idade", paciente->getIdade())
                                      : Json())
        .definir("setor", setor ? referencia(setor->getId(), setor->getNome()) : Json())
        .definir("posicaoFila", m_sistema.posicaoNaFila(atendimento))
        .definir("esperaEstimadaMin", fila ? Json(fila->estimarTempoDeFila(atendimento)) : Json())
        .definir("pendencias", atendimento->verificarPendencias())
        .definir("equipe", equipe)
        .definir("procedimentos", procedimentos);
}

Json ApiHospital::jsonReceita(const ReceitaMedica& receita) const {
    Json itens = Json::lista();
    for (const ItemReceita& item : receita.getItens()) {
        Medicamento* m = item.getMedicamento();
        itens.adicionar(Json::objeto()
            .definir("medicamento", m ? Json(m->getNome()) : Json())
            .definir("dosagem", item.getDosagem())
            .definir("quantidade", item.getQuantidade())
            .definir("uso", item.getDescricaoUso()));
    }
    Atendimento* atendimento = m_sistema.atendimentoDaReceita(receita.getId());
    ProfissionalSaude* medico = receita.getMedico();
    Paciente* paciente = receita.getPaciente();
    return Json::objeto()
        .definir("id", receita.getId())
        .definir("data", receita.getData())
        .definir("observacoes", receita.getObservacoes())
        .definir("emitida", receita.foiEmitida())
        .definir("medico", medico ? Json::objeto().definir("nome", medico->getNome())
                                                  .definir("registro", medico->getRegistro())
                                  : Json())
        .definir("paciente", paciente ? referencia(paciente->getId(), paciente->getNome()) : Json())
        .definir("atendimentoId", atendimento ? Json(atendimento->getId()) : Json())
        .definir("itens", itens)
        .definir("texto", receita.gerarTexto());
}

Json ApiHospital::jsonLeito(Leito* leito, int numero) const {
    Paciente* paciente = leito->getPaciente();
    return Json::objeto()
        .definir("id", leito->getId())
        .definir("numero", numero)
        .definir("status", Sistema::textoStatusLeito(leito->getStatus()))
        .definir("paciente", paciente ? referencia(paciente->getId(), paciente->getNome()) : Json());
}

Json ApiHospital::jsonRecurso(RecursoHospitalar* recurso) const {
    Json json = Json::objeto()
        .definir("id", recurso->getId())
        .definir("nome", recurso->getNome())
        .definir("descricao", recurso->getDescricao());
    if (auto* equipamento = dynamic_cast<Equipamento*>(recurso)) {
        json.definir("tipo", "equipamento");
        json.definir("status", Sistema::textoStatusEquipamento(equipamento->getStatus()));
    } else if (auto* material = dynamic_cast<Material*>(recurso)) {
        json.definir("tipo", "material");
        json.definir("quantidade", material->getQuantidade());
        json.definir("unidade", material->getUnidadeMedida());
    }
    return json;
}

Json ApiHospital::jsonFila(Setor* setor) const {
    FilaAtendimento* fila = m_sistema.filaDoSetor(setor->getId());
    Json itens = Json::lista();
    for (Atendimento* a : fila->getFila()) {
        itens.adicionar(jsonAtendimento(a));
    }
    double esperaUltimo = fila->estaVazia() ? 0.0 : fila->estimarTempoDeFila(fila->getFila().back());
    std::string diagnostico = m_sistema.getFluxo().detectarGargalos(fila);
    return Json::objeto()
        .definir("setor", referencia(setor->getId(), setor->getNome()))
        .definir("tamanho", fila->getTamanho())
        .definir("esperaUltimoMin", esperaUltimo)
        .definir("gargalo", diagnostico.rfind("Gargalo", 0) == 0)
        .definir("diagnostico", diagnostico)
        .definir("itens", itens);
}

Json ApiHospital::jsonSetor(Setor* setor) const {
    Json leitos = Json::lista();
    int numero = 1;
    for (Leito* leito : setor->getLeitos()) {
        leitos.adicionar(jsonLeito(leito, numero++));
    }
    Json especialidades = Json::lista();
    for (Especialidade* e : setor->getEspecialidades()) {
        especialidades.adicionar(Json::objeto().definir("id", e->getId())
                                               .definir("nome", e->getNome())
                                               .definir("descricao", e->getDescricao()));
    }
    Json recursos = Json::lista();
    for (RecursoHospitalar* r : setor->consultarRecursos()) {
        recursos.adicionar(jsonRecurso(r));
    }
    int capacidade = setor->getCapacidade();
    int lotacao = setor->calcularLotacao();
    return Json::objeto()
        .definir("id", setor->getId())
        .definir("nome", setor->getNome())
        .definir("descricao", setor->getDescricao())
        .definir("complexidade", Sistema::textoComplexidade(setor->getComplexidade()))
        .definir("capacidade", capacidade)
        .definir("lotacao", lotacao)
        .definir("leitosDisponiveis", static_cast<int>(setor->consultarLeitosDisponiveis().size()))
        .definir("ocupacaoPercentual", capacidade > 0 ? 100.0 * lotacao / capacidade : 0.0)
        .definir("sobrecarga", m_sistema.setorSobrecarregado(setor))
        .definir("filaTamanho", m_sistema.filaDoSetor(setor->getId())->getTamanho())
        .definir("leitos", leitos)
        .definir("especialidades", especialidades)
        .definir("recursos", recursos);
}

Json ApiHospital::jsonPainel() const {
    int aguardando = 0, emAtendimento = 0, finalizados = 0;
    for (const auto& a : m_sistema.getAtendimentos()) {
        if (m_sistema.foiCancelado(a.get())) continue;
        switch (a->getStatus()) {
            case StatusAtendimento::EM_ESPERA: aguardando++; break;
            case StatusAtendimento::EM_ATENDIMENTO: emAtendimento++; break;
            case StatusAtendimento::FINALIZADO: finalizados++; break;
        }
    }
    int leitosTotal = 0, leitosOcupados = 0;
    Json setores = Json::lista();
    Json filas = Json::lista();
    for (Setor* setor : m_sistema.getHospital()->getSetores()) {
        leitosTotal += setor->getCapacidade();
        leitosOcupados += setor->calcularLotacao();
        setores.adicionar(jsonSetor(setor));
        filas.adicionar(jsonFila(setor));
    }
    Json alertas = Json::lista();
    const auto& historico = m_sistema.getNotificacoes().getHistoricoNotificacoes();
    for (auto it = historico.rbegin(); it != historico.rend() && alertas.itens().size() < 6; ++it) {
        alertas.adicionar(*it);
    }
    Hospital* hospital = m_sistema.getHospital();
    return Json::objeto()
        .definir("hospital", Json::objeto().definir("nome", hospital->getNome())
                                           .definir("endereco", hospital->getEndereco()))
        .definir("aguardando", aguardando)
        .definir("emAtendimento", emAtendimento)
        .definir("finalizados", finalizados)
        .definir("pacientes", static_cast<int>(m_sistema.getPacientes().size()))
        .definir("leitosTotal", leitosTotal)
        .definir("leitosOcupados", leitosOcupados)
        .definir("setores", setores)
        .definir("filas", filas)
        .definir("alertas", alertas)
        .definir("atualizadoEm", SistemaHospitalar::dataHoraAtual());
}


// ================================================================ Rotas

void ApiHospital::registrarRotas(ServidorHttp& servidor) {
    SistemaHospitalar& s = m_sistema;

    // ---------------------------------------------------------- Sessão (públicas)
    // Só nome e endereço: a lista de usuários não é mais exposta antes do login
    servidor.registrar("GET", "/api/hospital", [this](const RequisicaoHttp&) {
        Hospital* h = m_sistema.getHospital();
        RespostaHttp resposta;
        resposta.corpo = Json::objeto().definir("nome", h->getNome())
                                       .definir("endereco", h->getEndereco()).serializar();
        return resposta;
    });

    // Tela de entrada: lista de quem pode entrar, separada por perfil (protótipo sem senha)
    servidor.registrar("GET", "/api/entrar", [this](const RequisicaoHttp&) {
        Json lista = Json::lista();
        for (Usuario* u : m_sistema.listarUsuarios()) {
            std::string detalhe;
            if (auto* p = dynamic_cast<ProfissionalSaude*>(u)) {
                detalhe = (p->temEspecialidade() ? p->getEspecialidadeNome() + ", " : std::string()) + p->getRegistro();
            } else if (dynamic_cast<Administrador*>(u) != nullptr) {
                detalhe = "Administração do hospital";
            } else if (auto* f = dynamic_cast<Funcionario*>(u)) {
                detalhe = f->temSetor() ? "Recepção, " + f->getSetorNome() : "Recepção";
            } else if (auto* a = dynamic_cast<Acompanhante*>(u)) {
                detalhe = a->getParentesco() + (a->getPaciente() ? " de " + a->getPaciente()->getNome() : std::string());
            } else {
                detalhe = std::to_string(u->getIdade()) + " anos";
            }
            lista.adicionar(Json::objeto()
                .definir("id", u->getId())
                .definir("nome", u->getNome())
                .definir("tipo", m_sistema.tipoUsuario(u))
                .definir("detalhe", detalhe));
        }
        RespostaHttp resposta;
        resposta.corpo = lista.serializar();
        return resposta;
    });

    servidor.registrar("POST", "/api/sessao", [this](const RequisicaoHttp& req) {
        try {
            Json corpo = corpoJson(req);
            Usuario* usuario = m_sistema.entrar(corpo.inteiro("usuarioId", -1));
            std::string token = criarToken();
            m_sessoes[token] = usuario->getId();
            RespostaHttp resposta;
            resposta.corpo = Json::objeto().definir("token", token)
                                           .definir("usuario", jsonUsuario(usuario)).serializar();
            return resposta;
        } catch (const std::out_of_range& e) {
            return respostaErro(404, "Essa pessoa não está mais cadastrada. Atualize a página.");
        } catch (const std::exception& e) {
            return respostaErro(400, e.what());
        }
    });

    servidor.registrar("GET", "/api/sessao", protegida([this](const RequisicaoHttp&, Usuario* u) {
        return jsonUsuario(u);
    }));

    servidor.registrar("DELETE", "/api/sessao", protegida([this](const RequisicaoHttp& req, Usuario*) {
        m_sessoes.erase(req.cabecalho("x-sessao"));
        return jsonOk("Sessão encerrada.");
    }));

    // ---------------------------------------------------------- Painel
    servidor.registrar("GET", "/api/painel", protegida([this, &s](const RequisicaoHttp&, Usuario* u) {
        if (dynamic_cast<Funcionario*>(u) == nullptr) {
            throw std::domain_error("O painel é exclusivo da equipe do hospital.");
        }
        return jsonPainel();
    }));

    // ---------------------------------------------------------- Área do paciente / acompanhante
    servidor.registrar("GET", "/api/minha-area", protegida([this, &s](const RequisicaoHttp&, Usuario* u) {
        Paciente* paciente = dynamic_cast<Paciente*>(u);
        if (auto* acompanhante = dynamic_cast<Acompanhante*>(u)) {
            paciente = acompanhante->getPaciente();
        }
        if (paciente == nullptr) {
            throw std::out_of_range("Não há paciente vinculado a este usuário.");
        }
        s.exigirAcessoAoPaciente(u, paciente);
        return jsonPacienteDetalhe(paciente, true);
    }));

    // ---------------------------------------------------------- Setores e estrutura
    servidor.registrar("GET", "/api/setores", protegida([this, &s](const RequisicaoHttp&, Usuario* u) {
        if (dynamic_cast<Funcionario*>(u) == nullptr) {
            throw std::domain_error("Apenas a equipe do hospital vê os setores.");
        }
        Json lista = Json::lista();
        for (Setor* setor : s.getHospital()->getSetores()) {
            lista.adicionar(jsonSetor(setor));
        }
        return lista;
    }));

    servidor.registrar("POST", "/api/setores", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        return jsonSetor(s.criarSetor(u, c.texto("nome"), c.texto("descricao"),
                                      SistemaHospitalar::complexidadeDeTexto(c.texto("complexidade", "MEDIA")),
                                      c.inteiro("leitos", 0)));
    }, 201));

    servidor.registrar("DELETE", "/api/setores/{id}", protegida([&s](const RequisicaoHttp& req, Usuario* u) {
        s.removerSetor(u, req.parametroInt("id"));
        return jsonOk("Setor removido.");
    }));

    servidor.registrar("POST", "/api/setores/{id}/leitos", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        s.adicionarLeito(u, req.parametroInt("id"));
        return jsonSetor(s.buscarSetor(req.parametroInt("id")));
    }, 201));

    servidor.registrar("POST", "/api/setores/{id}/especialidades", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        s.adicionarEspecialidade(u, req.parametroInt("id"), c.texto("nome"), c.texto("descricao"));
        return jsonSetor(s.buscarSetor(req.parametroInt("id")));
    }, 201));

    servidor.registrar("POST", "/api/setores/{id}/equipamentos", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        return jsonRecurso(s.adicionarEquipamento(u, req.parametroInt("id"), c.texto("nome"), c.texto("descricao")));
    }, 201));

    servidor.registrar("POST", "/api/setores/{id}/materiais", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        return jsonRecurso(s.adicionarMaterial(u, req.parametroInt("id"), c.texto("nome"), c.texto("descricao"),
                                               c.texto("unidade"), c.numero("quantidade", -1)));
    }, 201));

    servidor.registrar("POST", "/api/leitos/{id}/{acao}", protegida([&s](const RequisicaoHttp& req, Usuario* u) {
        int id = req.parametroInt("id");
        std::string acao = req.parametros.at("acao");
        if (acao == "alocar") {
            s.alocarLeito(u, id, corpoJson(req).inteiro("pacienteId", -1));
        } else if (acao == "liberar") {
            s.liberarLeito(u, id);
        } else if (acao == "bloquear") {
            s.bloquearLeito(u, id);
        } else if (acao == "desbloquear") {
            s.desbloquearLeito(u, id);
        } else {
            throw std::out_of_range("Ação de leito desconhecida: " + acao);
        }
        return jsonOk("Leito atualizado.");
    }));

    servidor.registrar("POST", "/api/recursos/{id}/equipamento", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        int id = req.parametroInt("id");
        s.operarEquipamento(u, id, corpoJson(req).texto("acao"));
        return jsonRecurso(s.buscarRecurso(id).recurso);
    }));

    servidor.registrar("POST", "/api/recursos/{id}/material", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        int id = req.parametroInt("id");
        Json c = corpoJson(req);
        s.movimentarMaterial(u, id, c.texto("acao"), c.numero("quantidade", 0));
        return jsonRecurso(s.buscarRecurso(id).recurso);
    }));

    // ---------------------------------------------------------- Filas
    servidor.registrar("GET", "/api/filas", protegida([this, &s](const RequisicaoHttp&, Usuario* u) {
        if (dynamic_cast<Funcionario*>(u) == nullptr) {
            throw std::domain_error("Apenas a equipe do hospital vê as filas completas.");
        }
        Json lista = Json::lista();
        for (Setor* setor : s.getHospital()->getSetores()) {
            lista.adicionar(jsonFila(setor));
        }
        return lista;
    }));

    servidor.registrar("POST", "/api/setores/{id}/chamar", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        return jsonAtendimento(s.chamarProximo(u, req.parametroInt("id")));
    }));

    servidor.registrar("POST", "/api/setores/{id}/atender", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        return jsonAtendimento(s.atenderProximo(u, req.parametroInt("id")));
    }));

    // ---------------------------------------------------------- Pacientes
    servidor.registrar("GET", "/api/pacientes", protegida([this, &s](const RequisicaoHttp&, Usuario* u) {
        if (dynamic_cast<Funcionario*>(u) == nullptr) {
            throw std::domain_error("Apenas a equipe do hospital vê a lista de pacientes.");
        }
        Json lista = Json::lista();
        for (const auto& p : s.getPacientes()) {
            lista.adicionar(jsonPacienteResumo(p.get()));
        }
        return lista;
    }));

    servidor.registrar("POST", "/api/pacientes", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        return jsonPacienteResumo(s.cadastrarPaciente(u, c.texto("nome"), c.texto("cpf"), c.inteiro("idade", -1)));
    }, 201));

    servidor.registrar("GET", "/api/pacientes/{id}", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Paciente* paciente = s.buscarPaciente(req.parametroInt("id"));
        s.exigirAcessoAoPaciente(u, paciente);
        bool ehEquipe = dynamic_cast<Funcionario*>(u) != nullptr;
        return jsonPacienteDetalhe(paciente, !ehEquipe);
    }));

    servidor.registrar("POST", "/api/pacientes/{id}/acompanhante", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        Acompanhante* a = s.cadastrarAcompanhante(u, req.parametroInt("id"), c.texto("nome"), c.texto("cpf"),
                                                  c.inteiro("idade", -1), c.texto("parentesco"));
        return jsonUsuario(a);
    }, 201));

    // ---------------------------------------------------------- Atendimentos
    servidor.registrar("GET", "/api/atendimentos", protegida([this, &s](const RequisicaoHttp&, Usuario* u) {
        if (dynamic_cast<Funcionario*>(u) == nullptr) {
            throw std::domain_error("Apenas a equipe do hospital vê todos os atendimentos.");
        }
        Json lista = Json::lista();
        const auto& todos = s.getAtendimentos();
        for (auto it = todos.rbegin(); it != todos.rend(); ++it) {
            lista.adicionar(jsonAtendimento(it->get()));
        }
        return lista;
    }));

    servidor.registrar("GET", "/api/atendimentos/{id}", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Atendimento* a = s.buscarAtendimento(req.parametroInt("id"));
        s.exigirAcessoAoPaciente(u, a->getPaciente());
        return jsonAtendimento(a);
    }));

    servidor.registrar("POST", "/api/atendimentos", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        return jsonAtendimento(s.abrirAtendimento(u, c.inteiro("pacienteId", -1), c.inteiro("setorId", 0),
                                                  c.inteiro("prioridade", 0), c.numero("tempoEstimadoMin", 0)));
    }, 201));

    servidor.registrar("POST", "/api/atendimentos/{id}/{acao}", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        int id = req.parametroInt("id");
        std::string acao = req.parametros.at("acao");
        Json c = corpoJson(req);

        if (acao == "assumir") {
            s.assumirAtendimento(u, id);
        } else if (acao == "prioridade") {
            s.alterarPrioridade(u, id, c.inteiro("prioridade", 0));
        } else if (acao == "transferir") {
            s.transferirSetor(u, id, c.inteiro("setorId", 0));
        } else if (acao == "cancelar") {
            s.cancelarAtendimento(u, id);
        } else if (acao == "procedimentos") {
            s.adicionarProcedimento(u, id, c.texto("nome"), c.texto("descricao"), c.texto("tipo"),
                                    c.inteiro("duracaoMin", 0));
        } else if (acao == "executar") {
            s.executarProcedimentos(u, id);
        } else if (acao == "finalizar") {
            s.finalizarAtendimento(u, id);
        } else if (acao == "receitas") {
            std::vector<ItemPrescricao> itens;
            for (const Json& item : c["itens"].itens()) {
                itens.push_back({item.inteiro("medicamentoId", -1), item.texto("dosagem"),
                                 item.inteiro("quantidade", 0), item.texto("uso")});
            }
            s.emitirReceita(u, id, c.texto("observacoes"), itens);
        } else {
            throw std::out_of_range("Ação de atendimento desconhecida: " + acao);
        }
        return jsonAtendimento(s.buscarAtendimento(id));
    }));

    // ---------------------------------------------------------- Equipe
    servidor.registrar("GET", "/api/funcionarios", protegida([this, &s](const RequisicaoHttp&, Usuario* u) {
        if (dynamic_cast<Funcionario*>(u) == nullptr) {
            throw std::domain_error("Apenas a equipe do hospital vê a lista de funcionários.");
        }
        Json lista = Json::lista();
        for (const auto& f : s.getFuncionarios()) {
            lista.adicionar(jsonFuncionario(f.get()));
        }
        return lista;
    }));

    servidor.registrar("POST", "/api/funcionarios", protegida([this, &s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        std::string cargo = c.texto("cargo");
        if (cargo == "profissional") {
            return jsonUsuario(s.cadastrarProfissional(u, c.texto("nome"), c.texto("cpf"), c.inteiro("idade", -1),
                                                       c.texto("registro"), c.inteiro("setorId", 0),
                                                       c.inteiro("especialidadeId", 0)));
        }
        if (cargo == "atendente") {
            return jsonUsuario(s.cadastrarAtendente(u, c.texto("nome"), c.texto("cpf"), c.inteiro("idade", -1),
                                                    c.inteiro("setorId", 0)));
        }
        throw std::invalid_argument("Escolha o cargo: profissional de saúde ou atendente.");
    }, 201));

    // ---------------------------------------------------------- Medicamentos e receitas
    servidor.registrar("GET", "/api/medicamentos", protegida([&s](const RequisicaoHttp&, Usuario*) {
        Json lista = Json::lista();
        for (const auto& m : s.getMedicamentos()) {
            lista.adicionar(Json::objeto().definir("id", m->getId())
                                          .definir("nome", m->getNome())
                                          .definir("descricao", m->getDescricao()));
        }
        return lista;
    }));

    servidor.registrar("POST", "/api/medicamentos", protegida([&s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        Medicamento* m = s.cadastrarMedicamento(u, c.texto("nome"), c.texto("descricao"));
        return Json::objeto().definir("id", m->getId()).definir("nome", m->getNome())
                             .definir("descricao", m->getDescricao());
    }, 201));

    servidor.registrar("GET", "/api/receitas", protegida([this, &s](const RequisicaoHttp&, Usuario* u) {
        if (dynamic_cast<Funcionario*>(u) == nullptr) {
            throw std::domain_error("Apenas a equipe do hospital vê todas as receitas.");
        }
        Json lista = Json::lista();
        for (const auto& p : s.getPacientes()) {
            for (const ReceitaMedica& r : p->getReceitas()) {
                lista.adicionar(jsonReceita(r));
            }
        }
        return lista;
    }));

    // ---------------------------------------------------------- Relatórios, notificações, auditoria
    servidor.registrar("GET", "/api/relatorios/{tipo}", protegida([&s](const RequisicaoHttp& req, Usuario* u) {
        std::string tipo = req.parametros.at("tipo");
        return Json::objeto().definir("tipo", tipo).definir("texto", s.gerarRelatorio(u, tipo))
                             .definir("geradoEm", SistemaHospitalar::dataHoraAtual());
    }));

    servidor.registrar("POST", "/api/relatorios/{tipo}/exportar", protegida([&s](const RequisicaoHttp& req, Usuario* u) {
        std::string caminho = s.exportarRelatorio(u, req.parametros.at("tipo"));
        return Json::objeto().definir("arquivo", caminho)
                             .definir("mensagem", "Relatório salvo em " + caminho);
    }));

    servidor.registrar("GET", "/api/notificacoes", protegida([&s](const RequisicaoHttp&, Usuario* u) {
        if (dynamic_cast<Funcionario*>(u) == nullptr) {
            throw std::domain_error("Apenas a equipe do hospital vê as notificações.");
        }
        Json lista = Json::lista();
        const auto& historico = s.getNotificacoes().getHistoricoNotificacoes();
        for (auto it = historico.rbegin(); it != historico.rend(); ++it) {
            lista.adicionar(*it);
        }
        return lista;
    }));

    servidor.registrar("GET", "/api/auditoria", protegida([&s](const RequisicaoHttp&, Usuario* u) {
        if (!s.podeGerenciarSetores(u)) {
            throw std::domain_error("Apenas administradores veem a auditoria.");
        }
        Json lista = Json::lista();
        const auto& historico = s.getAuditoria().consultarHistorico();
        for (auto it = historico.rbegin(); it != historico.rend(); ++it) {
            lista.adicionar(*it);
        }
        return lista;
    }));

    servidor.registrar("GET", "/api/configuracao", protegida([&s](const RequisicaoHttp&, Usuario*) {
        const GerenciadorFluxo& f = s.getFluxo();
        return Json::objeto().definir("limiteLotacao", f.getLimiteLotacaoAlerta())
                             .definir("limiteFila", f.getLimiteTamanhoFila())
                             .definir("limiteTempo", f.getLimiteTempoEspera());
    }));

    registrarRotasSimulacao(servidor);

    servidor.registrar("PUT", "/api/configuracao", protegida([&s](const RequisicaoHttp& req, Usuario* u) {
        Json c = corpoJson(req);
        s.configurarFluxo(u, c.inteiro("limiteLotacao", 0), c.inteiro("limiteFila", 0), c.numero("limiteTempo", 0));
        return jsonOk("Limites atualizados.");
    }));
}


// ================================================================ Simulação (administrador)

// ================================================================ Simulação

ApiHospital::Simulacao::Simulacao(int limiteLotacao, int limiteFila, double limiteTempo)
    : fluxo(limiteLotacao, limiteFila, limiteTempo) {
    simulador = std::make_unique<SimuladorHospitalar>(&fila, &fluxo, &notificacoes, &auditoria, true);
    simulador->setCenarioAtivo("Situação atual");
}

// Primeiro o simulador libera os leitos que ocupou (inclusive com pacientes do lote),
// depois os pacientes do lote podem ser apagados
ApiHospital::Simulacao::~Simulacao() {
    simulador.reset();
    descartarLotes();
}

void ApiHospital::Simulacao::descartarLotes() {
    for (const auto& atendimento : atendimentosLote) {
        fila.removerAtendimento(atendimento.get());
    }
    atendimentosLote.clear();
    pacientesLote.clear();
}

ApiHospital::Simulacao& ApiHospital::simulacaoAberta() {
    if (!m_simulacao) {
        throw std::invalid_argument("Nenhuma simulação aberta. Clique em Iniciar simulação.");
    }
    return *m_simulacao;
}

std::vector<Setor*> ApiHospital::setoresDoHospital() const {
    return m_sistema.getHospital()->getSetores();
}

Setor* ApiHospital::setorPorId(int id) const {
    for (Setor* setor : setoresDoHospital()) {
        if (setor->getId() == id) return setor;
    }
    throw std::out_of_range("Setor #" + std::to_string(id) + " não existe.");
}

// Pacientes fictícios do SimuladorHospitalar não estão cadastrados no sistema
bool ApiHospital::pacienteCadastrado(const Paciente* paciente) const {
    for (const auto& p : m_sistema.getPacientes()) {
        if (p.get() == paciente) return true;
    }
    return false;
}

Json ApiHospital::jsonSimulacao() const {
    if (!m_simulacao) {
        return Json::objeto().definir("ativa", false);
    }
    Simulacao& sim = *m_simulacao;

    Json setores = Json::lista();
    for (Setor* setor : setoresDoHospital()) {
        Json leitos = Json::lista();
        int numero = 1;
        for (Leito* leito : setor->getLeitos()) {
            std::string situacao = "LIVRE";
            Json paciente;
            if (leito->getStatus() == StatusLeito::BLOQUEADO) situacao = "REAL";
            if (leito->getStatus() == StatusLeito::OCUPADO) {
                situacao = pacienteCadastrado(leito->getPaciente()) ? "REAL" : "SIMULADO";
                paciente = Json(leito->getPaciente()->getNome());
            }
            leitos.adicionar(Json::objeto().definir("numero", numero++).definir("situacao", situacao)
                                 .definir("paciente", paciente));
        }
        int capacidade = setor->getCapacidade();
        int lotacao = setor->calcularLotacao();
        setores.adicionar(Json::objeto()
            .definir("id", setor->getId())
            .definir("nome", setor->getNome())
            .definir("complexidade", SistemaHospitalar::textoComplexidade(setor->getComplexidade()))
            .definir("capacidade", capacidade)
            .definir("lotacao", lotacao)
            .definir("livres", static_cast<int>(setor->consultarLeitosDisponiveis().size()))
            .definir("ocupacaoPercentual", capacidade > 0 ? 100.0 * lotacao / capacidade : 0.0)
            .definir("sobrecarga", capacidade > 0 && sim.fluxo.monitorarSobrecargas(setor))
            .definir("leitos", leitos));
    }

    const FilaAtendimento& fila = sim.fila;
    Json itens = Json::lista();
    for (Atendimento* a : fila.getFila()) {
        Paciente* p = a->getPaciente();
        itens.adicionar(Json::objeto()
            .definir("id", a->getId())
            .definir("nome", p ? p->getNome() : a->getIdPaciente())
            .definir("idade", p ? Json(p->getIdade()) : Json())
            .definir("prioridade", a->getPrioridade())
            .definir("tempoMin", a->getTempoEstimadoMin())
            .definir("esperaMin", fila.estimarTempoDeFila(a)));
    }

    Json chamadas = Json::lista();
    for (auto it = sim.chamadas.rbegin(); it != sim.chamadas.rend(); ++it) {
        chamadas.adicionar(Json::objeto()
            .definir("paciente", it->paciente)
            .definir("prioridade", it->prioridade)
            .definir("status", it->status)
            .definir("setor", it->setor.empty() ? Json() : Json(it->setor))
            .definir("leito", it->leito > 0 ? Json(it->leito) : Json())
            .definir("resultado", it->resultado));
    }

    auto invertida = [](const std::vector<std::string>& origem) {
        Json lista = Json::lista();
        for (auto it = origem.rbegin(); it != origem.rend(); ++it) lista.adicionar(*it);
        return lista;
    };
    Json cenarios = Json::lista();
    for (const std::string& c : sim.cenariosSalvos) cenarios.adicionar(c);

    return Json::objeto()
        .definir("ativa", true)
        .definir("cenarioAtivo", sim.simulador->getCenarioAtivo())
        .definir("setores", setores)
        .definir("fila", Json::objeto()
            .definir("tamanho", fila.getTamanho())
            .definir("esperaUltimoMin", fila.estaVazia() ? 0.0 : fila.estimarTempoDeFila(fila.getFila().back()))
            .definir("diagnostico", sim.fluxo.detectarGargalos(&fila))
            .definir("itens", itens))
        .definir("chamadas", chamadas)
        .definir("cenariosSalvos", cenarios)
        .definir("comparacao", sim.cenariosSalvos.size() >= 2 ? Json(sim.simulador->compararCenarios()) : Json())
        .definir("log", invertida(sim.auditoria.consultarHistorico()))
        .definir("notificacoes", invertida(sim.notificacoes.getHistoricoNotificacoes()));
}

void ApiHospital::registrarRotasSimulacao(ServidorHttp& servidor) {
    // Toda rota de simulação é exclusiva do administrador
    auto exigirAdmin = [this](Usuario* u) {
        if (!m_sistema.podeGerenciarSetores(u)) {
            throw std::domain_error("A simulação é exclusiva da administração.");
        }
    };

    servidor.registrar("GET", "/api/simulacao", protegida([this, exigirAdmin](const RequisicaoHttp&, Usuario* u) {
        exigirAdmin(u);
        return jsonSimulacao();
    }));

    servidor.registrar("POST", "/api/simulacao", protegida([this, exigirAdmin](const RequisicaoHttp&, Usuario* u) {
        exigirAdmin(u);
        m_simulacao.reset();   // desfaz a anterior, se houver
        const GerenciadorFluxo& real = m_sistema.getFluxo();
        m_simulacao = std::make_unique<Simulacao>(real.getLimiteLotacaoAlerta(), real.getLimiteTamanhoFila(),
                                                  real.getLimiteTempoEspera());
        m_sistema.registrarAcao(u, "Abriu uma simulação", "SimuladorHospitalar; tudo é desfeito ao encerrar");
        return jsonSimulacao();
    }, 201));

    servidor.registrar("DELETE", "/api/simulacao", protegida([this, exigirAdmin](const RequisicaoHttp&, Usuario* u) {
        exigirAdmin(u);
        m_simulacao.reset();
        return jsonSimulacao();
    }));

    servidor.registrar("POST", "/api/simulacao/{acao}", protegida([this, exigirAdmin](const RequisicaoHttp& req, Usuario* u) {
        exigirAdmin(u);
        Simulacao& sim = simulacaoAberta();
        SimuladorHospitalar& simulador = *sim.simulador;
        std::string acao = req.parametros.at("acao");
        Json c = corpoJson(req);
        Json resposta = Json::objeto();

        if (acao == "disponibilidade") {
            simulador.simularDisponibilidade(setorPorId(c.inteiro("setorId", -1)), c.booleano("disponivel", false));
        } else if (acao == "sobrecarga") {
            int quantidade = c.inteiro("quantidade", 0);
            if (quantidade <= 0 || quantidade > 100) throw std::invalid_argument("Informe de 1 a 100 pacientes.");
            simulador.simularSobrecarga(setorPorId(c.inteiro("setorId", -1)), quantidade);
        } else if (acao == "lote") {
            // O ProcessadorLote lê o texto enviado pela página; depois de enfileirar, a posse dos
            // pacientes e atendimentos passa para a simulação (liberarPosse), que os apaga ao reiniciar
            ProcessadorLote processador;
            try {
                if (!processador.importarDeTexto(c.texto("csv"))) {
                    throw std::invalid_argument("o arquivo não tem nenhum paciente.");
                }
            } catch (const std::exception& e) {
                throw std::invalid_argument(std::string("Não foi possível carregar o lote: ") + e.what());
            }
            int inseridos = processador.processarPacientes(&sim.fila);
            for (Paciente* p : processador.getPacientesImportados()) sim.pacientesLote.emplace_back(p);
            for (Atendimento* a : processador.getAtendimentosImportados()) sim.atendimentosLote.emplace_back(a);
            processador.liberarPosse();
            if (inseridos == 0) {
                throw std::invalid_argument("Nenhum paciente do arquivo entrou na fila (já estavam nela?).");
            }
            sim.auditoria.registrarDecisao("[Simulacao: " + simulador.getCenarioAtivo() + "] Lote carregado (" +
                                               std::to_string(inseridos) + " pacientes)",
                                           "ProcessadorLote::importarDeTexto + processarPacientes");
            resposta.definir("carregados", inseridos);
        } else if (acao == "chamar") {
            if (sim.fila.estaVazia()) throw std::invalid_argument("A fila da simulação está vazia.");
            // O simulador chama o primeiro da fila (ordem de prioridade): guarda quem é para mostrar o resultado
            Atendimento* chamado = sim.fila.getFila().front();
            std::string resultado = simulador.simularProximoAtendimento(setoresDoHospital());

            Chamada chamada{chamado->getPaciente() ? chamado->getPaciente()->getNome() : chamado->getIdPaciente(),
                            chamado->getPrioridade(), Sistema::textoStatus(chamado->getStatus()),
                            "", 0, resultado};
            for (Setor* setor : setoresDoHospital()) {
                int numero = 1;
                for (Leito* leito : setor->getLeitos()) {
                    if (chamado->getPaciente() != nullptr && leito->getPaciente() == chamado->getPaciente()) {
                        chamada.setor = setor->getNome();
                        chamada.leito = numero;
                    }
                    numero++;
                }
            }
            sim.chamadas.push_back(chamada);
            resposta.definir("chamado", chamada.paciente).definir("resultado", resultado);
        } else if (acao == "cenario" || acao == "renomear") {
            std::string nome = c.texto("nome");
            if (nome.find_first_not_of(' ') == std::string::npos) throw std::invalid_argument("Dê um nome ao cenário.");
            simulador.setCenarioAtivo(nome);
            if (acao == "cenario") {
                simulador.registrarSnapshotCenario(nome, setoresDoHospital());
                sim.cenariosSalvos.push_back(nome);
            }
        } else if (acao == "resetar") {
            simulador.resetarSimulacao();   // libera os leitos e apaga os pacientes fictícios
            sim.descartarLotes();
            sim.chamadas.clear();
            sim.cenariosSalvos.clear();
            simulador.setCenarioAtivo("Situação atual");
        } else {
            throw std::out_of_range("Ação de simulação desconhecida: " + acao);
        }
        resposta.definir("estado", jsonSimulacao());
        return resposta;
    }));
}
