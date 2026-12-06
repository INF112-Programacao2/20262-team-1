#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

#include "../include/Acompanhante.h"
#include "../include/AcessoNegadoException.h"
#include "../include/Administrador.h"
#include "../include/Atendente.h"
#include "../include/Atendimento.h"
#include "../include/CadastroUsuarios.h"
#include "../include/ControleAcesso.h"
#include "../include/Especialidade.h"
#include "../include/FilaAtendimento.h"
#include "../include/GerenciadorFluxo.h"
#include "../include/Hospital.h"
#include "../include/Leito.h"
#include "../include/Paciente.h"
#include "../include/Procedimento.h"
#include "../include/ProfissionalSaude.h"
#include "../include/ServicoNotificacao.h"
#include "../include/Setor.h"
#include "../include/SimuladorHospitalar.h"

int main() {
    std::cout << "=================================================\n";
    std::cout << "        TESTE DE USUARIOS E CONTROLE DE ACESSO    \n";
    std::cout << "=================================================\n";

    Especialidade cardio(1, "Cardiologia", "Doencas do coracao");

    Acompanhante acomp(1, "Joana", "111.111.111-11", 45, "mae");
    ProfissionalSaude medico(2, "Dr. Carlos", "222.222.222-22", 40, "M001", "CRM-1234", &cardio);
    Atendente atendente(3, "Ana", "333.333.333-33", 30, "M002");
    Administrador admin(4, "Beto", "444.444.444-44", 50, "M003");

    // 1. Validacao dos dados do usuario (invalid_argument)
    std::cout << "\n[1] Validacao de dados do usuario:\n";
    bool lancou = false;

    try { Paciente p(10, "", "123", 20); } catch (const std::invalid_argument&) { lancou = true; }
    assert(lancou);   // nome vazio nao pode

    lancou = false;
    try { Paciente p(10, "Maria", "", 20); } catch (const std::invalid_argument&) { lancou = true; }
    assert(lancou);   // cpf vazio nao pode

    lancou = false;
    try { Atendente a(10, "Maria", "123", -1, "M9"); } catch (const std::invalid_argument&) { lancou = true; }
    assert(lancou);   // idade negativa nao pode (vale para os funcionarios tambem)

    Paciente valido(11, "Maria", "123", 20);
    lancou = false;
    try { valido.setNome(""); } catch (const std::invalid_argument&) { lancou = true; }
    assert(lancou);
    assert(valido.getNome() == "Maria");   // o nome antigo continua

    lancou = false;
    try { valido.setIdade(-5); } catch (const std::invalid_argument&) { lancou = true; }
    assert(lancou);
    assert(valido.getIdade() == 20);       // a idade antiga continua
    std::cout << "  [OK] Dados invalidos lancam invalid_argument e nao alteram o objeto.\n";

    // 2. Dados de cada tipo (polimorfismo via Usuario*)
    std::cout << "\n[2] Visualizando dados (polimorfismo via Usuario*):\n";
    Usuario* usuarios[] = {&acomp, &medico, &atendente, &admin};
    for (Usuario* u : usuarios) {
        u->visualizarDados();
    }
    assert(medico.getCargo() == "Profissional de saude");
    assert(atendente.getCargo() == "Atendente");
    assert(admin.getCargo() == "Administrador");

    // 3. Setor e especialidade guardados como copia (sem ponteiro solto)
    std::cout << "\n[3] Setor e especialidade do funcionario:\n";
    assert(!medico.temSetor());
    Setor* cardiologia = new Setor(10, "Cardiologia", "Setor do coracao");
    medico.setSetor(cardiologia);
    assert(medico.temSetor());
    assert(medico.getSetorId() == 10);
    assert(medico.getSetorNome() == "Cardiologia");
    delete cardiologia;   // o hospital pode apagar o setor, o funcionario nao quebra
    assert(medico.getSetorNome() == "Cardiologia");
    medico.visualizarDados();
    medico.setSetor(nullptr);
    assert(!medico.temSetor());

    Especialidade* ortopedia = new Especialidade(7, "Ortopedia", "Ossos");
    ProfissionalSaude medico2(5, "Dra. Lia", "555.555.555-55", 35, "M004", "CRM-9999", ortopedia);
    delete ortopedia;
    assert(medico2.temEspecialidade());
    assert(medico2.getEspecialidadeId() == 7);
    assert(medico2.getEspecialidadeNome() == "Ortopedia");
    medico2.setEspecialidade(nullptr);
    assert(!medico2.temEspecialidade());
    assert(medico.getEspecialidadeNome() == "Cardiologia");
    std::cout << "  [OK] Funcionario e profissional guardam id e nome, nao ponteiro.\n";

    // 4. Controle de acesso
    std::cout << "\n[4] Controle de acesso:\n";
    ControleAcesso acesso;
    assert(acesso.podeGerenciarSetores(&admin));
    assert(!acesso.podeGerenciarSetores(&atendente));
    assert(acesso.podeCadastrarUsuario(&admin));
    assert(!acesso.podeCadastrarUsuario(&medico));
    assert(acesso.podeGerenciarFila(&atendente));
    assert(!acesso.podeGerenciarFila(nullptr));
    assert(acesso.podeRealizarAtendimento(&medico));
    assert(!acesso.podeRealizarAtendimento(&acomp));
    assert(acesso.podeFinalizarAtendimento(&medico));
    assert(!acesso.podeFinalizarAtendimento(&atendente));

    acesso.exigirPermissao(acesso.podeGerenciarFila(&atendente), "gerenciar a fila");   // permitido, nao lanca
    lancou = false;
    try {
        acesso.exigirPermissao(acesso.podeGerenciarSetores(&atendente), "gerenciar setores");
    } catch (const AcessoNegadoException& e) {
        lancou = true;
        assert(std::string(e.what()).find("gerenciar setores") != std::string::npos);
    }
    assert(lancou);
    std::cout << "  [OK] Permissoes certas e AcessoNegadoException quando nao pode.\n";

    // 5. Atendente: fila, historico do paciente e notificacao
    std::cout << "\n[5] Atendente encaminhando para a fila:\n";
    FilaAtendimento fila;
    ServicoNotificacao notificador;
    Paciente pacienteA(20, "Paciente A", "111.000.000-01", 30);
    Atendimento* a1 = new Atendimento(1, 15.0, "P20", 1, "2026-12-06", &pacienteA);
    Atendimento* a2 = new Atendimento(5, 10.0, "Paciente B", 2, "2026-12-06", nullptr);

    assert(atendente.encaminharParaFila(a1, &fila, &notificador));
    assert(pacienteA.getAtendimentos().size() == 1);               // entrou no historico
    assert(notificador.getHistoricoNotificacoes().size() == 1);    // paciente foi avisado
    assert(atendente.encaminharParaFila(a2, &fila));               // sem notificador e sem paciente tambem funciona
    assert(!atendente.encaminharParaFila(a1, &fila, &notificador));   // repetido nao entra de novo
    assert(pacienteA.getAtendimentos().size() == 1);
    assert(notificador.getHistoricoNotificacoes().size() == 1);
    assert(!atendente.encaminharParaFila(nullptr, &fila));
    assert(!atendente.encaminharParaFila(a1, nullptr));
    fila.visualizarFila();

    // 6. Chamar proximo e profissional atendendo e finalizando
    std::cout << "\n[6] Chamando o proximo (Esperado: prioridade 5 primeiro):\n";
    Atendimento* proximo = atendente.chamarProximo(&fila, &notificador);
    assert(proximo == a2);
    assert(proximo->getStatus() == StatusAtendimento::EM_ATENDIMENTO);
    assert(notificador.getHistoricoNotificacoes().size() == 1);    // a2 nao tem paciente, nao avisa
    proximo = atendente.chamarProximo(&fila, &notificador);
    assert(proximo == a1);
    assert(notificador.getHistoricoNotificacoes().size() == 2);    // a1 tem paciente, foi chamado
    assert(atendente.chamarProximo(&fila) == nullptr);             // fila vazia

    assert(!medico.finalizarAtendimento(a1));      // ainda nao esta na equipe
    assert(medico.realizarAtendimento(a1));
    assert(medico.realizarAtendimento(a1));        // repetido nao deve duplicar
    assert(a1->getEquipeResponsavel().size() == 1);
    assert(!medico2.finalizarAtendimento(a1));     // quem nao e da equipe nao finaliza
    assert(!medico.realizarAtendimento(nullptr));
    assert(!medico.finalizarAtendimento(nullptr));

    a1->adicionarProcedimento(Procedimento(1, "Exame", "Raio X", "Exame", 20, &medico));
    assert(!medico.finalizarAtendimento(a1));      // tem procedimento pendente
    a1->executarProcedimentos();
    assert(medico.finalizarAtendimento(a1));
    assert(a1->getStatus() == StatusAtendimento::FINALIZADO);
    assert(!medico.realizarAtendimento(a1));       // finalizado nao recebe mais ninguem
    assert(!medico.finalizarAtendimento(a1));      // e nao finaliza duas vezes
    std::cout << "  [OK] Fila, historico, notificacoes e finalizacao funcionando.\n";

    // 7. Acompanhante e paciente ligados nos dois lados
    std::cout << "\n[7] Acompanhante:\n";
    Paciente pacienteB(21, "Pedro", "111.000.000-02", 70);
    Paciente pacienteC(22, "Rita", "111.000.000-03", 60);
    assert(!acomp.estaAutorizado());
    assert(acomp.consultarStatusPaciente().find("Nenhum paciente") != std::string::npos);

    pacienteB.setAcompanhante(&acomp);
    assert(acomp.getPaciente() == &pacienteB);
    assert(pacienteB.getAcompanhante() == &acomp);

    lancou = false;
    try { acomp.consultarStatusPaciente(); } catch (const AcessoNegadoException&) { lancou = true; }
    assert(lancou);                                // nao autorizado

    acomp.setAutorizado(true);
    assert(acomp.consultarStatusPaciente().find("ainda nao tem atendimento") != std::string::npos);

    Atendimento* a3 = new Atendimento(3, 10.0, "P21", 3, "2026-12-06", &pacienteB);
    pacienteB.adicionarAtendimento(a3);
    assert(acomp.consultarStatusPaciente().find("Em espera") != std::string::npos);
    a3->inicializar();
    assert(acomp.consultarStatusPaciente().find("Em atendimento") != std::string::npos);

    pacienteC.setAcompanhante(&acomp);             // troca de paciente
    assert(acomp.getPaciente() == &pacienteC);
    assert(pacienteC.getAcompanhante() == &acomp);
    assert(pacienteB.getAcompanhante() == nullptr);

    pacienteC.setAcompanhante(nullptr);            // remove a ligacao
    assert(acomp.getPaciente() == nullptr);
    assert(!pacienteC.temAcompanhante());
    acomp.visualizarDados();
    std::cout << "  [OK] Ligacao nos dois lados, autorizacao e status do paciente.\n";

    // 8. Administrador e hospital
    std::cout << "\n[8] Administrador gerenciando setores:\n";
    Hospital hospital("Hospital Teste", "Rua A, 10");
    admin.adicionarSetor(&hospital, new Setor(20, "UTI", "Terapia intensiva"));
    assert(hospital.buscarSetor(20) != nullptr);
    admin.removerSetor(&hospital, 20);
    assert(hospital.buscarSetor(20) == nullptr);
    std::cout << "  [OK] Setor adicionado e removido pelo administrador.\n";

    // 9. Simulador conferindo a permissao do operador
    std::cout << "\n[9] Simulador com ControleAcesso:\n";
    Setor uti(30, "UTI Teste", "Casos graves", NivelComplexidade::ALTA);
    uti.adicionarLeito(new Leito(300));
    std::vector<Setor*> setores = {&uti};
    FilaAtendimento filaSim;
    GerenciadorFluxo gerenciador;
    SimuladorHospitalar simulador(&filaSim, &gerenciador, nullptr, nullptr, true);
    Paciente pacienteD(23, "Paulo", "111.000.000-04", 55);
    Atendimento* a4 = new Atendimento(5, 10.0, "P23", 4, "2026-12-06", &pacienteD);
    filaSim.adicionarAtendimento(a4);

    lancou = false;
    try { simulador.simularProximoAtendimento(setores, &admin, &acesso); }
    catch (const AcessoNegadoException&) { lancou = true; }
    assert(lancou);
    assert(!filaSim.estaVazia());                  // negado, a fila nao foi mexida

    lancou = false;
    try { simulador.simularProximoAtendimento(setores, nullptr, &acesso); }
    catch (const AcessoNegadoException&) { lancou = true; }
    assert(lancou);

    simulador.simularProximoAtendimento(setores, &atendente, &acesso);
    assert(filaSim.estaVazia());                   // atendente pode
    assert(a4->getStatus() == StatusAtendimento::EM_ATENDIMENTO);
    std::cout << "  [OK] So atendente chama o proximo quando o ControleAcesso e passado.\n";

    // 10. Cadastro de usuarios (cpf nao pode repetir)
    std::cout << "\n[10] Cadastro de usuarios:\n";
    CadastroUsuarios cadastro;
    cadastro.cadastrar(new Paciente(40, "Lia", "999.000.000-01", 25));
    cadastro.cadastrar(new Atendente(41, "Teo", "999.000.000-02", 33, "M10"));
    assert(cadastro.getQuantidade() == 2);
    assert(cadastro.buscarPorCpf("999.000.000-02") != nullptr);
    assert(cadastro.buscarPorId(40)->getNome() == "Lia");
    assert(cadastro.buscarPorCpf("000") == nullptr);
    assert(cadastro.buscarPorId(99) == nullptr);

    lancou = false;
    try { cadastro.cadastrar(new Paciente(42, "Outra", "999.000.000-01", 30)); }
    catch (const std::invalid_argument&) { lancou = true; }
    assert(lancou);                                // cpf repetido
    assert(cadastro.getQuantidade() == 2);

    lancou = false;
    try { cadastro.cadastrar(nullptr); } catch (const std::invalid_argument&) { lancou = true; }
    assert(lancou);                                // nulo

    lancou = false;
    try { cadastro.cadastrar(new Paciente(43, "Zeca", "999.000.000-03", 20), &atendente, &acesso); }
    catch (const AcessoNegadoException&) { lancou = true; }
    assert(lancou);                                // atendente nao cadastra
    assert(cadastro.getQuantidade() == 2);

    cadastro.cadastrar(new Paciente(43, "Zeca", "999.000.000-03", 20), &admin, &acesso);
    assert(cadastro.getQuantidade() == 3);         // administrador cadastra
    assert(cadastro.remover(43));
    assert(!cadastro.remover(43));
    assert(cadastro.getQuantidade() == 2);
    cadastro.listar();
    std::cout << "  [OK] Cadastro sem cpf repetido e com permissao do administrador.\n";

    delete a1;
    delete a2;
    delete a3;
    delete a4;

    std::cout << "\n=================================================\n";
    std::cout << "           TODOS OS TESTES CONCLUIDOS!           \n";
    std::cout << "=================================================\n";
    return 0;
}