#include "Setor.h"
#include "Leito.h"
#include "Paciente.h"
#include "Atendimento.h"
#include "FilaAtendimento.h"
#include "GerenciadorFluxo.h"
#include "SimuladorHospitalar.h"
#include "ProcessadorLote.h"
#include "StatusAtendimento.h"

#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

static int g_passou = 0;
static int g_falhou = 0;

void verificar(bool condicao, const std::string& nomeTeste) {
    if (condicao) {
        std::cout << "  [OK]     " << nomeTeste << "\n";
        g_passou++;
    } else {
        std::cout << "  [FALHOU] " << nomeTeste << "\n";
        g_falhou++;
    }
}

void titulo(const std::string& secao) {
    std::cout << "\n=== " << secao << " ===\n";
}

// ------------------------------------------------------------
// 1. Testes de Setor + NivelComplexidade
// ------------------------------------------------------------
void testarSetorComplexidade() {
    titulo("1. Setor e NivelComplexidade");

    // Construtor com 3 argumentos deve assumir MEDIA por padrao
    Setor ps(1, "Pronto Socorro", "Urgencia");
    verificar(ps.getComplexidade() == NivelComplexidade::MEDIA,
              "Construtor com 3 args assume NivelComplexidade::MEDIA");

    Setor uti(2, "UTI", "Terapia Intensiva", NivelComplexidade::ALTA);
    verificar(uti.getComplexidade() == NivelComplexidade::ALTA,
              "Construtor com 4 args guarda NivelComplexidade::ALTA");

    uti.setComplexidade(NivelComplexidade::BAIXA);
    verificar(uti.getComplexidade() == NivelComplexidade::BAIXA,
              "setComplexidade altera o nivel corretamente");
}

// ------------------------------------------------------------
// 2. Testes de GerenciadorFluxo (Complexidade + Pediatria)
// ------------------------------------------------------------
void testarGerenciadorFluxo() {
    titulo("2. GerenciadorFluxo (Complexidade e Pediatria)");

    Setor uti(1, "UTI", "Intensiva", NivelComplexidade::ALTA);
    uti.adicionarLeito(new Leito(101));

    Setor ps(2, "Pronto Socorro", "Urgencia", NivelComplexidade::MEDIA);
    ps.adicionarLeito(new Leito(201));

    Setor clinica(3, "Clinica Medica", "Ambulatorio", NivelComplexidade::BAIXA);
    clinica.adicionarLeito(new Leito(301));

    Setor pediatria(4, "Pediatria", "Infantil", NivelComplexidade::MEDIA);
    pediatria.adicionarLeito(new Leito(401));

    std::vector<Setor*> setores = {&uti, &ps, &clinica, &pediatria};
    GerenciadorFluxo gf(80, 10, 60.0);

    // Adulto Emergencia (P5) -> deve ir para UTI (ALTA)
    Paciente adultoCritico(1, "Carlos", "111.111.111-11", 55);
    Atendimento atCritico(5, 45.0, "P1", 1, "2026-12-05", &adultoCritico);
    Setor* rec1 = gf.recomendarProximoSetor(&atCritico, setores);
    verificar(rec1 == &uti, "Adulto P5 (Emergencia) recomendado para UTI (ALTA)");

    // Adulto Leve (P1) -> deve ir para Clinica Medica (BAIXA)
    Paciente adultoLeve(2, "Ana", "222.222.222-22", 30);
    Atendimento atLeve(1, 15.0, "P2", 2, "2026-12-05", &adultoLeve);
    Setor* rec2 = gf.recomendarProximoSetor(&atLeve, setores);
    verificar(rec2 == &clinica, "Adulto P1 (Nao Urgente) recomendado para Clinica Medica (BAIXA)");

    // Crianca (8 anos, P3) -> deve priorizar Pediatria
    Paciente crianca(3, "Lucas", "333.333.333-33", 8);
    Atendimento atCrianca(3, 25.0, "P3", 3, "2026-12-05", &crianca);
    Setor* rec3 = gf.recomendarProximoSetor(&atCrianca, setores);
    verificar(rec3 == &pediatria, "Crianca (8 anos, P3) recomendada para Pediatria");

    // Adulto P3 com PS lotado -> NAO pode ser jogado na Pediatria
    Paciente ocupante(99, "Ocupante", "999.999.999-99", 40);
    ps.buscarLeito(201)->alocarPaciente(&ocupante);

    Paciente adultoUrg(4, "Marcos", "444.444.444-44", 45);
    Atendimento atUrg(3, 30.0, "P4", 4, "2026-12-05", &adultoUrg);
    Setor* rec4 = gf.recomendarProximoSetor(&atUrg, setores);
    verificar(rec4 != &pediatria, "Adulto NAO e encaminhado para Pediatria mesmo com PS lotado");

    // Sobrecarga: PS esta com 1/1 leitos ocupados (100% >= 80%)
    verificar(gf.monitorarSobrecargas(&ps), "monitorarSobrecargas detecta PS em 100%");
    verificar(!gf.monitorarSobrecargas(&clinica), "monitorarSobrecargas retorna false para Clinica vazia");

    // Se UTI e PS lotarem, adulto P5 nao deve ir para Clinica (BAIXA) nem Pediatria
    uti.buscarLeito(101)->alocarPaciente(&ocupante);
    Setor* rec5 = gf.recomendarProximoSetor(&atCritico, setores);
    verificar(rec5 == nullptr, "Adulto P5 retorna nullptr quando UTI e PS estao lotados (nao cai em BAIXA)");
}

// ------------------------------------------------------------
// 3. Testes de SimuladorHospitalar (status EM_ATENDIMENTO + reset)
// ------------------------------------------------------------
void testarSimuladorHospitalar() {
    titulo("3. SimuladorHospitalar (Alocacao, Status e Reset)");

    Setor uti(1, "UTI", "Intensiva", NivelComplexidade::ALTA);
    uti.adicionarLeito(new Leito(10));
    uti.adicionarLeito(new Leito(11));

    Setor clinica(2, "Clinica Medica", "Leves", NivelComplexidade::BAIXA);
    clinica.adicionarLeito(new Leito(20));

    std::vector<Setor*> setores = {&uti, &clinica};

    FilaAtendimento fila;
    GerenciadorFluxo gf;
    SimuladorHospitalar sim(&fila, &gf, nullptr, nullptr, true); // headless = true

    Paciente p1(10, "Maria Grave", "123.456.789-00", 62);
    Atendimento at1(5, 40.0, "P10", 100, "2026-12-05", &p1);
    fila.adicionarAtendimento(&at1);

    verificar(at1.getStatus() == StatusAtendimento::EM_ESPERA,
              "Atendimento inicia com status EM_ESPERA");

    sim.registrarSnapshotCenario("Antes", setores);

    std::string res = sim.simularProximoAtendimento(setores);
    verificar(at1.getStatus() == StatusAtendimento::EM_ATENDIMENTO,
              "simularProximoAtendimento atualiza status para EM_ATENDIMENTO");
    verificar(uti.calcularLotacao() == 1,
              "Paciente grave foi alocado em um leito da UTI");
    verificar(fila.estaVazia(),
              "Fila ficou vazia apos chamar o unico paciente");

    sim.simularSobrecarga(&uti, 1);
    verificar(uti.calcularLotacao() == 2,
              "simularSobrecarga ocupou o segundo leito da UTI");

    sim.registrarSnapshotCenario("Depois", setores);
    std::string comp = sim.compararCenarios();
    verificar(comp.find("Antes") != std::string::npos && comp.find("Depois") != std::string::npos,
              "compararCenarios gera relatorio com os dois cenarios");

    sim.resetarSimulacao();
    verificar(uti.calcularLotacao() == 0,
              "resetarSimulacao libera todos os leitos alterados");
}

// ------------------------------------------------------------
// 4. Testes de ProcessadorLote (importarDeTexto, liberarPosse, try/catch)
// ------------------------------------------------------------
void testarProcessadorLote() {
    titulo("4. ProcessadorLote (Upload Texto, Multiplos Lotes e Excecoes)");

    FilaAtendimento fila;
    std::vector<Paciente*> pacientesHospital;
    std::vector<Atendimento*> atendimentosHospital;

    // Lote 1: com BOM UTF-8, quebra de linha Windows (\r\n), comentario e espacos extras
    std::string csv1 =
        "\xEF\xBB\xBF"
        "idPaciente;nome;cpf;idade;prioridade;tempoEstimadoMin;idAtendimento;data\r\n"
        "# comentario ignorado\r\n"
        "\r\n"
        "101 ; Joao Silva ; 111.222.333-44 ; 45 ; 5 ; 30.5 ; 501 ; 2026-12-05 \r\n"
        "102;Maria Souza;222.333.444-55;7;3;20.0;502;2026-12-05\r\n";

    // Lote 2: segundo arquivo enviado em seguida pela atendente
    std::string csv2 =
        "idPaciente;nome;cpf;idade;prioridade;tempoEstimadoMin;idAtendimento;data\n"
        "103;Pedro Costa;333.444.555-66;28;1;10.0;503;2026-12-05\n";

    {
        // Escopo interno para provar que o destrutor de ProcessadorLote NAO apaga
        // os ponteiros depois de liberarPosse()
        ProcessadorLote proc1;
        bool ok1 = proc1.importarDeTexto(csv1);
        verificar(ok1 && proc1.getQuantidadeImportada() == 2,
                  "importarDeTexto le CSV com BOM UTF-8, \\r\\n e espacos");

        int enf1 = proc1.processarPacientes(&fila);
        verificar(enf1 == 2, "processarPacientes enfileira os 2 pacientes do Lote 1");

        for (Paciente* p : proc1.getPacientesImportados()) pacientesHospital.push_back(p);
        for (Atendimento* a : proc1.getAtendimentosImportados()) atendimentosHospital.push_back(a);
        proc1.liberarPosse();

        ProcessadorLote proc2;
        bool ok2 = proc2.importarDeTexto(csv2);
        verificar(ok2 && proc2.getQuantidadeImportada() == 1,
                  "Segundo lote importado independentemente");

        int enf2 = proc2.processarPacientes(&fila);
        verificar(enf2 == 1, "processarPacientes enfileira paciente do Lote 2");

        for (Paciente* p : proc2.getPacientesImportados()) pacientesHospital.push_back(p);
        for (Atendimento* a : proc2.getAtendimentosImportados()) atendimentosHospital.push_back(a);
        proc2.liberarPosse();
    } // proc1 e proc2 sao destruidos aqui!

    verificar(fila.getTamanho() == 3,
              "Fila manteve os 3 pacientes apos destruicao dos ProcessadorLote");
    verificar(pacientesHospital.size() == 3 && pacientesHospital[0]->getNome() == "Joao Silva",
              "Ponteiros continuam validos na memoria apos liberarPosse()");

    // Limpeza manual dos ponteiros cuja posse foi transferida
    for (Atendimento* a : atendimentosHospital) delete a;
    for (Paciente* p : pacientesHospital) delete p;

    // --- Testes de excecoes (try/catch) ---
    ProcessadorLote procErro;

    bool pegouVazio = false;
    try { procErro.importarDeTexto(""); }
    catch (const std::invalid_argument&) { pegouVazio = true; }
    verificar(pegouVazio, "Lanca excecao para CSV vazio");

    bool pegouColunas = false;
    try { procErro.importarDeTexto("1;SoTres;Colunas\n"); }
    catch (const std::runtime_error&) { pegouColunas = true; }
    verificar(pegouColunas, "Lanca excecao para linha com menos de 8 colunas");

    bool pegouIdadeNeg = false;
    try { procErro.importarDeTexto("1;Fulano;000; -5 ;3;10;1;2026-12-05\n"); }
    catch (const std::runtime_error&) { pegouIdadeNeg = true; }
    verificar(pegouIdadeNeg, "Lanca excecao para idade negativa");

    bool pegouArquivoInexistente = false;
    try {
        procErro.setArquivoEntrada("caminho/que/nao/existe.csv");
        procErro.importarDados();
    } catch (const std::runtime_error&) {
        pegouArquivoInexistente = true;
    }
    verificar(pegouArquivoInexistente, "Lanca excecao ao tentar abrir arquivo inexistente");
}

int main() {
    testarSetorComplexidade();
    testarGerenciadorFluxo();
    testarSimuladorHospitalar();
    testarProcessadorLote();

    std::cout << "\n========================================\n"
              << "RESULTADO: " << g_passou << " passou | " << g_falhou << " falhou\n"
              << "========================================\n";

    return (g_falhou == 0) ? 0 : 1;
}