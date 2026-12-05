#include "../include/GerenciadorFluxo.h"
#include "../include/Atendimento.h"
#include "../include/FilaAtendimento.h"
#include "../include/Paciente.h"
#include "../include/Setor.h"

#include <algorithm>
#include <cctype>
#include <string>

namespace {
    std::string paraMinusculo(std::string s) {
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        return s;
    }

    bool ehSetorPediatrico(const Setor* setor) {
        std::string texto = paraMinusculo(setor->getNome() + " " + setor->getDescricao());
        return texto.find("pediatr")  != std::string::npos ||
               texto.find("infantil") != std::string::npos ||
               texto.find("crianc")   != std::string::npos ||
               texto.find("crianç")   != std::string::npos ||
               texto.find("neonat")   != std::string::npos;
    }

    // Avalia a compatibilidade entre a gravidade do paciente e a complexidade do setor.
    // Retorno: 1 = ideal, 2 = alternativa/contingencia, 0 = incompativel.
    int avaliarAdequacao(NivelComplexidade complexidade, int prioridade) {
        // Muito Urgente (4) ou Emergencia (5): prioridade maxima para ALTA (UTI), MEDIA como contingencia
        if (prioridade >= 4) {
            if (complexidade == NivelComplexidade::ALTA)  return 1;
            if (complexidade == NivelComplexidade::MEDIA) return 2;
            return 0; // Nunca envia caso critico para setor de baixa complexidade
        }

        // Urgente (3): ideal em MEDIA (PS/Enfermaria), BAIXA como contingencia
        if (prioridade == 3) {
            if (complexidade == NivelComplexidade::MEDIA) return 1;
            if (complexidade == NivelComplexidade::BAIXA) return 2;
            return 0; // Nao ocupa leito de alta complexidade (UTI)
        }

        // Nao Urgente (1) ou Pouco Urgente (2): ideal em BAIXA, MEDIA como contingencia
        if (complexidade == NivelComplexidade::BAIXA) return 1;
        if (complexidade == NivelComplexidade::MEDIA) return 2;
        return 0; // Nunca ocupa leito de alta complexidade (UTI)
    }
}

GerenciadorFluxo::GerenciadorFluxo(int alertaLotacao, int alertaFila, double alertaTempo) 
    : m_limiteLotacaoAlerta(alertaLotacao), m_limiteTamanhoFila(alertaFila), m_limiteTempoEspera(alertaTempo) {}

GerenciadorFluxo::~GerenciadorFluxo() {}

void GerenciadorFluxo::setLimiteLotacaoAlerta(int limite) {
    m_limiteLotacaoAlerta = limite;
}

int GerenciadorFluxo::getLimiteLotacaoAlerta() const {
    return m_limiteLotacaoAlerta;
}

void GerenciadorFluxo::setLimitesFila(int tamanhoMax, double tempoMax) {
    m_limiteTamanhoFila = tamanhoMax;
    m_limiteTempoEspera = tempoMax;
}

int GerenciadorFluxo::getLimiteTamanhoFila() const {
    return m_limiteTamanhoFila;
}

double GerenciadorFluxo::getLimiteTempoEspera() const {
    return m_limiteTempoEspera;
}

Setor* GerenciadorFluxo::recomendarProximoSetor(Atendimento* a, const std::vector<Setor*>& setoresAtivos) {
    if (a == nullptr || setoresAtivos.empty()) {
        return nullptr;
    }

    Setor* melhorSetor = nullptr;
    int melhorAdequacao = 999;          // Menor valor = melhor encaixe clinico
    double menorTaxaOcupacao = 101.0;   // Desempate por menor percentual de lotacao

    int prioridade = a->getPrioridade();
    bool isEmergencia = (prioridade >= 4);
    bool temPaciente = (a->getPaciente() != nullptr);
    bool isAdulto  = (temPaciente && a->getPaciente()->getIdade() >= 18);
    bool isCrianca = (temPaciente && a->getPaciente()->getIdade() < 18);

    for (Setor* setor : setoresAtivos) {
        if (setor == nullptr || monitorarSobrecargas(setor)) {
            continue;
        }

        bool pediatrico = ehSetorPediatrico(setor);

        // Adulto nao e encaminhado para setores pediatricos
        if (isAdulto && pediatrico) {
            continue;
        }

        // Se for muito urgente/emergencia (4 ou 5), exige que o setor tenha leito livre
        if (isEmergencia && setor->consultarLeitosDisponiveis().empty()) {
            continue;
        }

        int capacidade = setor->getCapacidade();
        if (capacidade <= 0) {
            continue;
        }

        int adequacao = avaliarAdequacao(setor->getComplexidade(), prioridade);
        if (adequacao == 0) {
            continue; // Setor incompativel com a gravidade do paciente
        }

        // Da preferencia a setores pediatricos quando o paciente e crianca,
        // mantendo a prioridade da complexidade clinica (ex: crianca P5 vai para UTI se nao houver UTI pediatrica)
        adequacao = adequacao * 2 - (isCrianca && pediatrico ? 1 : 0);

        double taxaOcupacao = (static_cast<double>(setor->calcularLotacao()) / capacidade) * 100.0;

        // Prioriza primeiro a adequacao clinica; em caso de empate, balanceia pela menor lotacao
        if (adequacao < melhorAdequacao ||
            (adequacao == melhorAdequacao && taxaOcupacao < menorTaxaOcupacao)) {
            melhorAdequacao = adequacao;
            menorTaxaOcupacao = taxaOcupacao;
            melhorSetor = setor;
        }
    }

    return melhorSetor;
}

bool GerenciadorFluxo::verificarMudancaSetor(Atendimento* a) {
    if (a == nullptr) {
        return false;
    }
    
    // Se a prioridade do paciente subir para muito urgente/emergencia (4 ou 5),
    // sinaliza necessidade de transferencia para setor de alta complexidade
    return static_cast<int>(a->getPrioridade()) >= 4;
}

bool GerenciadorFluxo::monitorarSobrecargas(Setor* s) {
    if (s == nullptr) {
        return false;
    }
    
    int capacidade = s->getCapacidade();
    if (capacidade <= 0) {
        return true; // Evita divisao por zero e considera setor sem capacidade como indisponivel
    }
    
    int ocupacao = s->calcularLotacao();
    double percentualOcupacao = (static_cast<double>(ocupacao) / capacidade) * 100.0;
    
    return percentualOcupacao >= m_limiteLotacaoAlerta;
}

std::string GerenciadorFluxo::detectarGargalos(const FilaAtendimento* fila) const {
    if (fila == nullptr) {
        return "Erro: Fila nao identificada.";
    }

    // Verifica volume de pacientes na fila
    if (fila->getTamanho() >= m_limiteTamanhoFila) {
        return "Gargalo Critico: Fila muito longa! (" + 
               std::to_string(fila->getTamanho()) + " pacientes aguardando).";
    }

    // Verifica o tempo de espera projetado para o ultimo paciente da fila
    if (!fila->estaVazia()) {
        const auto& lista = fila->getFila();
        Atendimento* ultimoDaFila = lista.back();
        
        double tempoEsperaTotal = fila->estimarTempoDeFila(ultimoDaFila);
        
        if (tempoEsperaTotal >= m_limiteTempoEspera) {
            return "Gargalo de Tempo: Pacientes esperando mais de " + 
                   std::to_string(static_cast<int>(m_limiteTempoEspera)) + " minutos.";
        }
    }

    return "Fluxo normal na fila. Sem gargalos detectados.";
}

