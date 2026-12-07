/**
 * @file main.cpp
 * @brief Ponto de entrada do Sistema de Gestão de Atendimento e Fluxo Hospitalar.
 *
 * O programa tem dois modos:
 *
 *  - Interativo (padrão): sobe a interface web em http://localhost:8080
 *        ./bin/programa
 *        ./bin/programa --porta 9000
 *        ./bin/programa --rede                 (outros computadores da rede acessam)
 *    Os dados ficam no banco SQLite dados/hospital.db (Repositorio do grupo) e são
 *    carregados de lá ao abrir. --sem-banco deixa tudo só na memória.
 *
 *  - Headless (em lote, sem interface): lê um arquivo CSV de pacientes, coloca todos
 *    nas filas, simula a chamada e gera os relatórios em arquivo
 *        ./bin/programa --lote tests/lote_exemplo.csv
 *        ./bin/programa --lote pacientes.csv --chamar 3 --saida resultados
 *
 * Nos dois modos todas as operações passam pela fachada SistemaHospitalar, então as
 * mesmas regras valem sempre: permissões (ControleAcesso), auditoria (RegistroAuditoria),
 * notificações (ServicoNotificacao) e escolha de setor (GerenciadorFluxo).
 */

#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "Atendente.h"
#include <stdexcept>
#include "Paciente.h"
#include "ProcessadorLote.h"
#include "Setor.h"
#include "SistemaHospitalar.h"
#include "ApiHospital.h"
#include "ServidorHttp.h"

#ifdef _WIN32
    #include <windows.h>
#endif

constexpr int PORTA_PADRAO = 8080;
constexpr const char* PASTA_WEB = "web";
constexpr const char* PASTA_SAIDA_PADRAO = "relatorios";
constexpr const char* BANCO_PADRAO = "dados/hospital.db";
constexpr const char* NOME_HOSPITAL = "Hospital Universitário";
constexpr const char* ENDERECO_HOSPITAL = "Universidade Federal de Viçosa (UFV) - Viçosa, MG";

// Códigos de saída: o modo headless pode ser usado em scripts, que verificam o resultado
constexpr int SAIDA_OK = 0;
constexpr int SAIDA_ERRO = 1;
constexpr int SAIDA_LOTE_COM_FALHAS = 2;


// ====================================================================== Opções da linha de comando

/// Tudo o que pode ser passado ao programa
struct Opcoes {
    bool ajuda = false;
    bool aceitarRede = false;
    int porta = PORTA_PADRAO;
    std::string arquivoLote;                    ///< vazio = modo interativo
    std::string pastaSaida = PASTA_SAIDA_PADRAO;
    int quantidadeChamar = 0;                   ///< quantos pacientes chamar por setor no lote
    std::string arquivoBanco = BANCO_PADRAO;    ///< banco SQLite (Repositorio) da interface
    bool usarBanco = true;
};


int lerInteiro(const std::string& texto, const std::string& opcao) {
    char* fim = nullptr;
    long valor = std::strtol(texto.c_str(), &fim, 10);
    if (texto.empty() || fim == nullptr || *fim != '\0') {
        throw std::invalid_argument("O valor de " + opcao + " precisa ser um número inteiro.");
    }
    return static_cast<int>(valor);
}

Opcoes lerOpcoes(int argc, char* argv[]) {
    Opcoes opcoes;
    for (int i = 1; i < argc; i++) {
        std::string atual = argv[i];

        // Opções que precisam de um valor logo depois
        auto proximoValor = [&]() -> std::string {
            if (i + 1 >= argc) {
                throw std::invalid_argument("Faltou o valor depois de " + atual + ".");
            }
            return argv[++i];
        };

        if (atual == "--ajuda" || atual == "-h") {
            opcoes.ajuda = true;
        } else if (atual == "--rede") {
            opcoes.aceitarRede = true;
        } else if (atual == "--porta") {
            opcoes.porta = lerInteiro(proximoValor(), atual);
            if (opcoes.porta <= 0 || opcoes.porta > 65535) {
                throw std::invalid_argument("A porta precisa estar entre 1 e 65535.");
            }
        } else if (atual == "--banco") {
            opcoes.arquivoBanco = proximoValor();
        } else if (atual == "--sem-banco") {
            opcoes.usarBanco = false;
        } else if (atual == "--lote") {
            opcoes.arquivoLote = proximoValor();
        } else if (atual == "--saida") {
            opcoes.pastaSaida = proximoValor();
        } else if (atual == "--chamar") {
            opcoes.quantidadeChamar = lerInteiro(proximoValor(), atual);
            if (opcoes.quantidadeChamar < 0) {
                throw std::invalid_argument("--chamar não aceita número negativo.");
            }
        } else {
            throw std::invalid_argument("Opção desconhecida: " + atual + ". Use --ajuda para ver as opções.");
        }
    }

    if (opcoes.arquivoLote.empty() && opcoes.quantidadeChamar > 0) {
        throw std::invalid_argument("--chamar só funciona junto com --lote.");
    }
    return opcoes;
}

void mostrarAjuda() {
    std::cout <<
        "Sistema de Gestão de Atendimento e Fluxo Hospitalar\n\n"
        "Modo interativo (interface web):\n"
        "  programa                      abre a interface em http://localhost:" << PORTA_PADRAO << "\n"
        "  programa --porta N            usa outra porta\n"
        "  programa --rede               permite acesso de outros computadores da rede\n"
        "  programa --banco ARQUIVO.db   usa outro arquivo de banco (padrão: " << BANCO_PADRAO << ")\n"
        "  programa --sem-banco          não grava nada: os dados ficam só na memória\n\n"
        "Modo headless (em lote, sem interface):\n"
        "  programa --lote ARQUIVO.csv   processa o lote e gera os relatórios\n"
        "     --chamar N                 chama os N primeiros de cada fila depois da carga\n"
        "     --saida PASTA              onde salvar os relatórios (padrão: " << PASTA_SAIDA_PADRAO << ")\n\n"
        "Formato do CSV (separado por ';', mesmo do ProcessadorLote):\n"
        "  idPaciente;nome;cpf;idade;prioridade;tempoEstimadoMin;idAtendimento;data\n";
}


// ====================================================================== Modo interativo

int executarModoInterativo(const Opcoes& opcoes) {
    // Os arquivos da interface precisam estar acessíveis a partir da pasta atual
    if (!std::ifstream(std::string(PASTA_WEB) + "/index.html").good()) {
        std::cerr << "Não encontrei a pasta '" << PASTA_WEB << "'. Execute o programa a partir da "
                     "raiz do projeto (use 'make run').\n";
        return SAIDA_ERRO;
    }

    SistemaHospitalar sistema(NOME_HOSPITAL, ENDERECO_HOSPITAL);
    if (!opcoes.usarBanco) {
        sistema.carregarDadosDemonstracao();
        std::cout << "Sem banco de dados: nada será salvo ao fechar o programa.\n";
    } else {
        std::filesystem::path pasta = std::filesystem::path(opcoes.arquivoBanco).parent_path();
        if (!pasta.empty()) std::filesystem::create_directories(pasta);
        if (sistema.usarBanco(opcoes.arquivoBanco)) {
            std::cout << "Dados carregados de " << opcoes.arquivoBanco << ".\n";
        } else {
            std::cout << "Banco novo criado em " << opcoes.arquivoBanco << " com os dados de exemplo.\n";
        }
    }

    ServidorHttp servidor(opcoes.porta, PASTA_WEB, opcoes.aceitarRede);
    ApiHospital api(sistema);
    api.registrarRotas(servidor);
    servidor.iniciar();   // só retorna se o programa for encerrado
    return SAIDA_OK;
}


// ====================================================================== Modo headless

/// O lote é processado em nome do primeiro atendente cadastrado, como se fosse a recepção
Atendente* atendenteDoLote(const SistemaHospitalar& sistema) {
    for (const auto& funcionario : sistema.getFuncionarios()) {
        if (auto* atendente = dynamic_cast<Atendente*>(funcionario.get())) {
            return atendente;
        }
    }
    throw std::runtime_error("Não há atendente cadastrado para processar o lote.");
}

/// Resultado de um paciente do lote, para o resumo final
struct LinhaResumo {
    std::string nome;
    Atendimento* atendimento;   ///< nullptr se a linha foi recusada
    std::string erro;
};

/// Situação do atendimento no fim do processamento (depois das chamadas)
std::string situacaoFinal(const SistemaHospitalar& sistema, Atendimento* atendimento) {
    Setor* setor = sistema.setorDoAtendimento(atendimento);
    std::string nomeSetor = setor ? setor->getNome() : std::string("?");
    if (atendimento->getStatus() == StatusAtendimento::EM_ESPERA) {
        return "aguardando em " + nomeSetor + ", posição " +
               std::to_string(sistema.posicaoNaFila(atendimento)) + " (prioridade " +
               std::to_string(atendimento->getPrioridade()) + ")";
    }
    return "chamado para atendimento em " + nomeSetor;
}

void salvarArquivo(const std::filesystem::path& caminho, const std::string& conteudo) {
    std::ofstream arquivo(caminho);
    if (!arquivo.is_open()) {
        throw std::runtime_error("Não foi possível gravar " + caminho.string() + ".");
    }
    arquivo << conteudo;
}

int executarModoHeadless(const Opcoes& opcoes) {
    std::cout << "== Modo headless: processando " << opcoes.arquivoLote << "\n";

    SistemaHospitalar sistema(NOME_HOSPITAL, ENDERECO_HOSPITAL);
    sistema.carregarDadosDemonstracao();   // setores, leitos e equipe do hospital
    Atendente* recepcao = atendenteDoLote(sistema);

    // 1. Leitura e validação do arquivo: reaproveita o ProcessadorLote.
    //    Se o arquivo tiver erro de formato, ele lança exceção e nada é processado.
    ProcessadorLote leitor(opcoes.arquivoLote);
    leitor.importarDados();

    // 2. Cada paciente passa pela fachada: cadastro + abertura do atendimento.
    //    O setor é escolhido pelo GerenciadorFluxo (menor lotação). Uma linha com
    //    problema (CPF repetido, por exemplo) não impede as outras.
    std::vector<LinhaResumo> resumo;
    for (Atendimento* importado : leitor.getAtendimentosImportados()) {
        Paciente* dados = importado->getPaciente();
        try {
            Paciente* paciente = sistema.cadastrarPaciente(recepcao, dados->getNome(), dados->getCpf(),
                                                           dados->getIdade());
            Atendimento* atendimento = sistema.abrirAtendimento(recepcao, paciente->getId(), 0,
                                                                importado->getPrioridade(),
                                                                importado->getTempoEstimadoMin());
            resumo.push_back({dados->getNome(), atendimento, ""});
        } catch (const std::exception& e) {
            resumo.push_back({dados->getNome(), nullptr, e.what()});
        }
    }

    // 3. Simulação opcional: chama os primeiros de cada fila
    int chamados = 0;
    for (int rodada = 0; rodada < opcoes.quantidadeChamar; rodada++) {
        for (Setor* setor : sistema.getHospital()->getSetores()) {
            if (!sistema.filaDoSetor(setor->getId())->estaVazia()) {
                sistema.chamarProximo(recepcao, setor->getId());
                chamados++;
            }
        }
    }

    // 4. Relatórios em arquivo (usa a classe Relatorio pela fachada)
    std::filesystem::path pasta(opcoes.pastaSaida);
    std::filesystem::create_directories(pasta);

    std::string textoResumo = "RESUMO DO LOTE: " + opcoes.arquivoLote + "\n"
                              "Processado em " + SistemaHospitalar::dataHoraAtual() + "\n\n";
    int aceitos = 0;
    for (const LinhaResumo& linha : resumo) {
        if (linha.atendimento != nullptr) {
            textoResumo += "[OK]    " + linha.nome + ": " + situacaoFinal(sistema, linha.atendimento) + "\n";
            aceitos++;
        } else {
            textoResumo += "[ERRO]  " + linha.nome + ": recusado (" + linha.erro + ")\n";
        }
    }
    textoResumo += "\nTotal: " + std::to_string(resumo.size()) + " | aceitos: " + std::to_string(aceitos) +
                   " | recusados: " + std::to_string(resumo.size() - aceitos) +
                   " | chamados para atendimento: " + std::to_string(chamados) + "\n";

    std::string auditoria;
    for (const std::string& registro : sistema.getAuditoria().consultarHistorico()) {
        auditoria += registro + "\n";
    }

    salvarArquivo(pasta / "resumo_lote.txt", textoResumo);
    salvarArquivo(pasta / "relatorio_filas.txt", sistema.gerarRelatorio(recepcao, "filas"));
    salvarArquivo(pasta / "relatorio_ocupacao.txt", sistema.gerarRelatorio(recepcao, "ocupacao"));
    salvarArquivo(pasta / "auditoria.txt", auditoria);

    std::cout << textoResumo
              << "\nArquivos gerados em " << pasta.string() << ":\n"
              << "  resumo_lote.txt, relatorio_filas.txt, relatorio_ocupacao.txt, auditoria.txt\n";

    return aceitos == static_cast<int>(resumo.size()) ? SAIDA_OK : SAIDA_LOTE_COM_FALHAS;
}


// ====================================================================== Entrada

int main(int argc, char* argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);   // acentos corretos no terminal do Windows
#endif

    try {
        Opcoes opcoes = lerOpcoes(argc, argv);
        if (opcoes.ajuda) {
            mostrarAjuda();
            return SAIDA_OK;
        }
        if (!opcoes.arquivoLote.empty()) {
            return executarModoHeadless(opcoes);
        }
        return executarModoInterativo(opcoes);

    } catch (const std::invalid_argument& e) {   // opção de linha de comando inválida
        std::cerr << e.what() << "\n";
    } catch (const std::filesystem::filesystem_error& e) {
        std::cerr << "Erro ao acessar arquivos: " << e.what() << "\n";
    } catch (const std::exception& e) {
        // Inclui os erros do ProcessadorLote (arquivo ausente, linha mal formada)
        std::cerr << "Erro: " << e.what() << "\n";
    }
    return SAIDA_ERRO;
}
