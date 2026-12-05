#include "../include/ProcessadorLote.h"
#include "../include/Paciente.h"
#include "../include/Atendimento.h"
#include "../include/FilaAtendimento.h"
#include "../include/Prioridade.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {
    // Remove espacos/tabs/\r nas pontas da string
    std::string limparBordas(std::string s) {
        auto naoEspaco = [](unsigned char c) { return !std::isspace(c); };
        s.erase(s.begin(), std::find_if(s.begin(), s.end(), naoEspaco));
        s.erase(std::find_if(s.rbegin(), s.rend(), naoEspaco).base(), s.end());
        return s;
    }
}

ProcessadorLote::ProcessadorLote(const std::string& arquivoEntrada)
    : m_arquivoEntrada(arquivoEntrada) {}

ProcessadorLote::~ProcessadorLote() {
    // Garante que tudo que ainda estiver sob posse do processador seja apagado
    limparDados();
}

void ProcessadorLote::setArquivoEntrada(const std::string& caminho) {
    m_arquivoEntrada = caminho;
}

std::string ProcessadorLote::getArquivoEntrada() const {
    return m_arquivoEntrada;
}

void ProcessadorLote::limparDados() {
    for (Atendimento* a : m_atendimentosImportados) {
        delete a;
    }
    m_atendimentosImportados.clear();

    for (Paciente* p : m_pacientesImportados) {
        delete p;
    }
    m_pacientesImportados.clear();
}

void ProcessadorLote::liberarPosse() {
    // Limpa os vetores SEM dar delete — quem chamou assume a responsabilidade
    // pela memoria dos pacientes e atendimentos importados
    m_atendimentosImportados.clear();
    m_pacientesImportados.clear();
}

bool ProcessadorLote::importarDeStream(std::istream& fluxo) {
    // Limpa antes de ler para nao misturar com dados de uma importacao antiga
    limparDados();

    std::string linha;
    int numeroLinha = 0;

    // Formato esperado do CSV:
    // idPaciente;nome;cpf;idade;prioridade;tempoEstimadoMin;idAtendimento;data
    while (std::getline(fluxo, linha)) {
        numeroLinha++;

        // Remove BOM UTF-8 caso o CSV tenha sido salvo pelo Excel
        if (numeroLinha == 1 && linha.size() >= 3 &&
            static_cast<unsigned char>(linha[0]) == 0xEF &&
            static_cast<unsigned char>(linha[1]) == 0xBB &&
            static_cast<unsigned char>(linha[2]) == 0xBF) {
            linha.erase(0, 3);
        }

        // Remove '\r' (quebra de linha do Windows) e espacos extras nas pontas
        linha = limparBordas(linha);

        // Pula linhas em branco ou comentarios no arquivo
        if (linha.empty() || linha[0] == '#') {
            continue;
        }

        // Se a primeira linha util for o cabecalho do CSV, ignora ela
        if (linha.find("idPaciente") != std::string::npos) {
            continue;
        }

        // Quebra a linha nos ';' e limpa espacos de cada campo
        std::stringstream ss(linha);
        std::string campo;
        std::vector<std::string> colunas;

        while (std::getline(ss, campo, ';')) {
            colunas.push_back(limparBordas(campo));
        }

        if (colunas.size() < 8) {
            limparDados();
            throw std::runtime_error("Erro na linha " + std::to_string(numeroLinha) +
                                     ": colunas insuficientes (esperado 8, encontrado " +
                                     std::to_string(colunas.size()) + ").");
        }

        Paciente* paciente = nullptr;
        Atendimento* atendimento = nullptr;

        try {
            int idPaciente = std::stoi(colunas[0]);
            std::string nome = colunas[1];
            std::string cpf = colunas[2];
            int idade = std::stoi(colunas[3]);
            int prioridade = std::stoi(colunas[4]);
            double tempoEstimado = std::stod(colunas[5]);
            int idAtendimento = std::stoi(colunas[6]);
            std::string data = colunas[7];

            if (nome.empty()) {
                throw std::invalid_argument("nome do paciente vazio");
            }
            if (idade < 0 || tempoEstimado < 0.0) {
                throw std::invalid_argument("idade ou tempo estimado negativo");
            }

            // Trava a prioridade entre 1 e 5 caso venha algum numero fora da faixa
            prioridade = std::max(PRIORIDADE_MINIMA, std::min(PRIORIDADE_MAXIMA, prioridade));

            paciente = new Paciente(idPaciente, nome, cpf, idade);
            paciente->atualizarPrioridade(static_cast<Prioridade>(prioridade));

            std::string codigoPaciente = "P" + std::to_string(idPaciente);
            atendimento = new Atendimento(
                prioridade,
                tempoEstimado,
                codigoPaciente,
                idAtendimento,
                data,
                paciente
            );

            paciente->adicionarAtendimento(atendimento);

            m_pacientesImportados.push_back(paciente);
            m_atendimentosImportados.push_back(atendimento);

        } catch (const std::exception& e) {
            delete atendimento;
            delete paciente;
            limparDados();
            throw std::runtime_error("Erro na linha " + std::to_string(numeroLinha) + ": " + e.what());
        }
    }

    if (fluxo.bad()) {
        limparDados();
        throw std::runtime_error("Erro de leitura durante o processamento dos dados.");
    }

    return !m_atendimentosImportados.empty();
}

bool ProcessadorLote::importarDados() {
    if (m_arquivoEntrada.empty()) {
        throw std::invalid_argument("Caminho do arquivo de entrada nao informado.");
    }

    std::ifstream arquivo(m_arquivoEntrada);
    if (!arquivo.is_open()) {
        throw std::runtime_error("Nao foi possivel abrir o arquivo: " + m_arquivoEntrada);
    }

    bool ok = importarDeStream(arquivo);
    arquivo.close();
    return ok;
}

bool ProcessadorLote::importarDeTexto(const std::string& conteudoCsv) {
    if (conteudoCsv.empty()) {
        throw std::invalid_argument("Conteudo CSV vazio.");
    }

    std::istringstream fluxo(conteudoCsv);
    return importarDeStream(fluxo);
}

int ProcessadorLote::processarPacientes(FilaAtendimento* fila) {
    if (fila == nullptr) {
        throw std::invalid_argument("Fila de atendimento invalida (nula).");
    }

    if (m_atendimentosImportados.empty()) {
        return 0;
    }

    int enfileirados = 0;

    for (Atendimento* atendimento : m_atendimentosImportados) {
        if (atendimento != nullptr && fila->adicionarAtendimento(atendimento)) {
            enfileirados++;
        }
    }

    return enfileirados;
}

const std::vector<Paciente*>& ProcessadorLote::getPacientesImportados() const {
    return m_pacientesImportados;
}

const std::vector<Atendimento*>& ProcessadorLote::getAtendimentosImportados() const {
    return m_atendimentosImportados;
}

int ProcessadorLote::getQuantidadeImportada() const {
    return static_cast<int>(m_atendimentosImportados.size());
}