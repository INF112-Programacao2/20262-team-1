#include "ServidorHttp.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    using Soquete = SOCKET;
    constexpr Soquete SOQUETE_INVALIDO = INVALID_SOCKET;
    #define fecharSoquete closesocket
#else
    #include <arpa/inet.h>
    #include <netdb.h>
    #include <netinet/in.h>
    #include <sys/socket.h>
    #include <sys/select.h>
    #include <sys/time.h>
    #include <unistd.h>
    using Soquete = int;
    constexpr Soquete SOQUETE_INVALIDO = -1;
    #define fecharSoquete close
#endif

constexpr size_t TAMANHO_BUFFER = 8192;
constexpr size_t TAMANHO_MAXIMO_CORPO = 1024 * 1024;   // 1 MB é mais que suficiente
constexpr int TEMPO_LIMITE_LEITURA_S = 10;  // conexão sem requisição completa é fechada depois disso
constexpr size_t MAXIMO_CONEXOES = 50;      // o select do Windows aceita até 64 sockets

namespace {

std::string minusculo(std::string texto) {
    std::transform(texto.begin(), texto.end(), texto.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return texto;
}

// Decodifica %20 e afins de uma URL
std::string decodificarUrl(const std::string& texto) {
    std::string saida;
    for (size_t i = 0; i < texto.size(); i++) {
        if (texto[i] == '%' && i + 2 < texto.size()) {
            saida += static_cast<char>(std::strtol(texto.substr(i + 1, 2).c_str(), nullptr, 16));
            i += 2;
        } else {
            saida += texto[i];
        }
    }
    return saida;
}

bool enviarTudo(Soquete soquete, const std::string& dados) {
    size_t enviado = 0;
    while (enviado < dados.size()) {
        int n = send(soquete, dados.data() + enviado,
                     static_cast<int>(dados.size() - enviado), 0);
        if (n <= 0) {
            return false;
        }
        enviado += static_cast<size_t>(n);
    }
    return true;
}

enum class EstadoLeitura { INCOMPLETA, COMPLETA, INVALIDA };

// Tenta montar a requisição com os bytes recebidos até agora (cabeçalhos + corpo pelo Content-Length)
EstadoLeitura analisarRequisicao(const std::string& dados, RequisicaoHttp& requisicao) {
    size_t fimCabecalho = dados.find("\r\n\r\n");
    if (fimCabecalho == std::string::npos) {
        return dados.size() > TAMANHO_MAXIMO_CORPO ? EstadoLeitura::INVALIDA : EstadoLeitura::INCOMPLETA;
    }

    requisicao = RequisicaoHttp();
    std::istringstream linhas(dados.substr(0, fimCabecalho));
    std::string linha;
    std::getline(linhas, linha);
    std::istringstream primeiraLinha(linha);
    std::string alvo;
    primeiraLinha >> requisicao.metodo >> alvo;
    if (requisicao.metodo.empty() || alvo.empty()) {
        return EstadoLeitura::INVALIDA;
    }

    size_t interrogacao = alvo.find('?');   // ignora query string
    requisicao.caminho = decodificarUrl(alvo.substr(0, interrogacao));

    while (std::getline(linhas, linha)) {
        if (!linha.empty() && linha.back() == '\r') {
            linha.pop_back();
        }
        size_t doisPontos = linha.find(':');
        if (doisPontos == std::string::npos) {
            continue;
        }
        std::string valor = linha.substr(doisPontos + 1);
        valor.erase(0, valor.find_first_not_of(' '));
        requisicao.cabecalhos[minusculo(linha.substr(0, doisPontos))] = valor;
    }

    size_t tamanhoCorpo = static_cast<size_t>(
        std::strtoul(requisicao.cabecalho("content-length").c_str(), nullptr, 10));
    if (tamanhoCorpo > TAMANHO_MAXIMO_CORPO) {
        return EstadoLeitura::INVALIDA;
    }
    if (dados.size() - (fimCabecalho + 4) < tamanhoCorpo) {
        return EstadoLeitura::INCOMPLETA;
    }
    requisicao.corpo = dados.substr(fimCabecalho + 4, tamanhoCorpo);
    return EstadoLeitura::COMPLETA;
}

// Conexão aceita que ainda não mandou a requisição inteira
struct ConexaoPendente {
    Soquete soquete;
    std::string dados;
    std::chrono::steady_clock::time_point inicio;
};

} // namespace


// ---------------------------------------------------------------- Requisição

std::string RequisicaoHttp::cabecalho(const std::string& nome) const {
    auto it = cabecalhos.find(minusculo(nome));
    return it == cabecalhos.end() ? "" : it->second;
}

int RequisicaoHttp::parametroInt(const std::string& nome) const {
    auto it = parametros.find(nome);
    if (it == parametros.end()) {
        return -1;
    }
    char* fim = nullptr;
    long valor = std::strtol(it->second.c_str(), &fim, 10);
    return (fim != nullptr && *fim == '\0') ? static_cast<int>(valor) : -1;
}


// ---------------------------------------------------------------- Servidor

ServidorHttp::ServidorHttp(int porta, const std::string& pastaEstatica, bool aceitarRede)
    : m_porta(porta),
      m_pastaEstatica(pastaEstatica),
      m_aceitarRede(aceitarRede) {}

// IPs desta máquina na rede local (ex.: 192.168.0.15), para mostrar ao usuário
std::vector<std::string> ServidorHttp::enderecosLocais() {
    std::vector<std::string> enderecos;
    char nomeMaquina[256];
    if (gethostname(nomeMaquina, sizeof(nomeMaquina)) != 0) {
        return enderecos;
    }
    addrinfo dicas{};
    dicas.ai_family = AF_INET;
    addrinfo* resultado = nullptr;
    if (getaddrinfo(nomeMaquina, nullptr, &dicas, &resultado) != 0) {
        return enderecos;
    }
    for (addrinfo* p = resultado; p != nullptr; p = p->ai_next) {
        char texto[INET_ADDRSTRLEN];
        auto* ipv4 = reinterpret_cast<sockaddr_in*>(p->ai_addr);
        if (inet_ntop(AF_INET, &ipv4->sin_addr, texto, sizeof(texto)) == nullptr) {
            continue;
        }
        std::string ip = texto;
        if (ip.rfind("127.", 0) != 0 &&
            std::find(enderecos.begin(), enderecos.end(), ip) == enderecos.end()) {
            enderecos.push_back(ip);
        }
    }
    freeaddrinfo(resultado);
    return enderecos;
}

void ServidorHttp::registrar(const std::string& metodo, const std::string& padrao,
                             Tratador tratador) {
    m_rotas.push_back({metodo, dividirCaminho(padrao), tratador});
}

std::vector<std::string> ServidorHttp::dividirCaminho(const std::string& caminho) {
    std::vector<std::string> partes;
    std::istringstream fluxo(caminho);
    std::string parte;
    while (std::getline(fluxo, parte, '/')) {
        if (!parte.empty()) {
            partes.push_back(parte);
        }
    }
    return partes;
}

bool ServidorHttp::rotaCorresponde(const Rota& rota, const std::vector<std::string>& partes,
                                   std::map<std::string, std::string>& parametros) const {
    if (rota.partes.size() != partes.size()) {
        return false;
    }
    std::map<std::string, std::string> encontrados;
    for (size_t i = 0; i < partes.size(); i++) {
        const std::string& esperado = rota.partes[i];
        if (esperado.size() > 2 && esperado.front() == '{' && esperado.back() == '}') {
            encontrados[esperado.substr(1, esperado.size() - 2)] = partes[i];
        } else if (esperado != partes[i]) {
            return false;
        }
    }
    parametros = encontrados;
    return true;
}

RespostaHttp ServidorHttp::despachar(RequisicaoHttp& requisicao) const {
    std::vector<std::string> partes = dividirCaminho(requisicao.caminho);

    bool caminhoExiste = false;
    for (const Rota& rota : m_rotas) {
        std::map<std::string, std::string> parametros;
        if (!rotaCorresponde(rota, partes, parametros)) {
            continue;
        }
        caminhoExiste = true;
        if (rota.metodo == requisicao.metodo) {
            requisicao.parametros = parametros;
            return rota.tratador(requisicao);
        }
    }

    if (caminhoExiste) {
        return {405, "application/json; charset=utf-8", "{\"erro\":\"Metodo nao permitido\"}"};
    }
    if (!partes.empty() && partes[0] == "api") {
        return {404, "application/json; charset=utf-8", "{\"erro\":\"Rota nao encontrada\"}"};
    }
    return servirArquivo(requisicao.caminho);
}

RespostaHttp ServidorHttp::servirArquivo(const std::string& caminho) const {
    // Bloqueia ".." para ninguém ler arquivos fora da pasta web
    if (caminho.find("..") != std::string::npos) {
        return {403, "text/plain; charset=utf-8", "Acesso negado"};
    }
    std::string relativo = (caminho == "/" || caminho.empty()) ? "/index.html" : caminho;
    std::ifstream arquivo(m_pastaEstatica + relativo, std::ios::binary);
    if (!arquivo.is_open()) {
        return {404, "text/plain; charset=utf-8", "Arquivo nao encontrado"};
    }
    std::ostringstream conteudo;
    conteudo << arquivo.rdbuf();
    return {200, tipoPorExtensao(relativo), conteudo.str()};
}

std::string ServidorHttp::tipoPorExtensao(const std::string& caminho) {
    auto termina = [&](const std::string& ext) {
        return caminho.size() >= ext.size() &&
               caminho.compare(caminho.size() - ext.size(), ext.size(), ext) == 0;
    };
    if (termina(".html")) return "text/html; charset=utf-8";
    if (termina(".css"))  return "text/css; charset=utf-8";
    if (termina(".js"))   return "application/javascript; charset=utf-8";
    if (termina(".svg"))  return "image/svg+xml";
    if (termina(".png"))  return "image/png";
    if (termina(".ico"))  return "image/x-icon";
    return "application/octet-stream";
}

std::string ServidorHttp::textoStatus(int status) {
    switch (status) {
        case 200: return "OK";
        case 201: return "Created";
        case 400: return "Bad Request";
        case 401: return "Unauthorized";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        default:  return "Internal Server Error";
    }
}

void ServidorHttp::iniciar() {
#ifdef _WIN32
    WSADATA dadosWinsock;
    if (WSAStartup(MAKEWORD(2, 2), &dadosWinsock) != 0) {
        throw std::runtime_error("Nao foi possivel iniciar o Winsock");
    }
#endif

    Soquete servidor = socket(AF_INET, SOCK_STREAM, 0);
    if (servidor == SOQUETE_INVALIDO) {
        throw std::runtime_error("Nao foi possivel criar o socket");
    }

    int reutilizar = 1;
    setsockopt(servidor, SOL_SOCKET, SO_REUSEADDR,
               reinterpret_cast<const char*>(&reutilizar), sizeof(reutilizar));

    sockaddr_in endereco{};
    endereco.sin_family = AF_INET;
    // INADDR_ANY aceita conexões de outros computadores; LOOPBACK só desta máquina
    endereco.sin_addr.s_addr = htonl(m_aceitarRede ? INADDR_ANY : INADDR_LOOPBACK);
    endereco.sin_port = htons(static_cast<unsigned short>(m_porta));

    if (bind(servidor, reinterpret_cast<sockaddr*>(&endereco), sizeof(endereco)) != 0) {
        fecharSoquete(servidor);
        throw std::runtime_error("A porta " + std::to_string(m_porta) +
                           " ja esta em uso. Feche o outro programa ou use outra porta.");
    }
    if (listen(servidor, 16) != 0) {
        fecharSoquete(servidor);
        throw std::runtime_error("Nao foi possivel escutar na porta " + std::to_string(m_porta));
    }

    std::cout << "Interface web disponivel em http://localhost:" << m_porta << "\n";
    if (m_aceitarRede) {
        std::vector<std::string> ips = enderecosLocais();
        if (ips.empty()) {
            std::cout << "Em outros computadores da rede, use o IP desta maquina (veja com 'ipconfig')"
                         " seguido de :" << m_porta << "\n";
        }
        for (const std::string& ip : ips) {
            std::cout << "Em outros computadores da mesma rede: http://" << ip << ":" << m_porta << "\n";
        }
    }
    std::cout << "Abra esse endereco no navegador. Para encerrar, pressione Ctrl+C." << std::endl;

    // Várias conexões ao mesmo tempo: o select() avisa quais já têm dados para ler.
    // Assim uma conexão parada (o Chrome abre algumas "por precaução") não trava as outras.
    std::vector<ConexaoPendente> pendentes;
    char buffer[TAMANHO_BUFFER];

    auto responder = [this](Soquete cliente, RequisicaoHttp& requisicao) {
        RespostaHttp resposta;
        try {
            resposta = despachar(requisicao);
        } catch (const std::exception& e) {
            // Nenhum erro derruba o servidor: vira resposta 500
            std::cerr << "Erro interno em " << requisicao.caminho << ": " << e.what() << "\n";
            resposta = {500, "application/json; charset=utf-8",
                        "{\"erro\":\"Erro interno no servidor\"}"};
        }
        std::ostringstream saida;
        saida << "HTTP/1.1 " << resposta.status << " " << textoStatus(resposta.status) << "\r\n"
              << "Content-Type: " << resposta.tipoConteudo << "\r\n"
              << "Content-Length: " << resposta.corpo.size() << "\r\n"
              << "Cache-Control: no-store\r\n"
              << "Connection: close\r\n\r\n"
              << resposta.corpo;
        enviarTudo(cliente, saida.str());
    };

    while (true) {
        fd_set prontos;
        FD_ZERO(&prontos);
        FD_SET(servidor, &prontos);
        Soquete maior = servidor;
        for (const ConexaoPendente& c : pendentes) {
            FD_SET(c.soquete, &prontos);
            if (c.soquete > maior) maior = c.soquete;
        }

        timeval espera{1, 0};
        int quantidade = select(static_cast<int>(maior) + 1, &prontos, nullptr, nullptr, &espera);
        if (quantidade < 0) {
            continue;
        }

        if (FD_ISSET(servidor, &prontos)) {
            Soquete cliente = accept(servidor, nullptr, nullptr);
            if (cliente != SOQUETE_INVALIDO) {
                if (pendentes.size() >= MAXIMO_CONEXOES) {
                    fecharSoquete(cliente);
                } else {
                    pendentes.push_back({cliente, "", std::chrono::steady_clock::now()});
                }
            }
        }

        auto agora = std::chrono::steady_clock::now();
        for (size_t i = 0; i < pendentes.size();) {
            ConexaoPendente& c = pendentes[i];
            bool encerrar = false;

            if (FD_ISSET(c.soquete, &prontos)) {
                int n = recv(c.soquete, buffer, static_cast<int>(sizeof(buffer)), 0);
                if (n <= 0) {
                    encerrar = true;
                } else {
                    c.dados.append(buffer, static_cast<size_t>(n));
                    RequisicaoHttp requisicao;
                    EstadoLeitura estado = analisarRequisicao(c.dados, requisicao);
                    if (estado == EstadoLeitura::COMPLETA) {
                        responder(c.soquete, requisicao);
                        encerrar = true;
                    } else if (estado == EstadoLeitura::INVALIDA) {
                        encerrar = true;
                    }
                }
            } else if (agora - c.inicio > std::chrono::seconds(TEMPO_LIMITE_LEITURA_S)) {
                encerrar = true;   // conexão parada há muito tempo
            }

            if (encerrar) {
                fecharSoquete(c.soquete);
                pendentes.erase(pendentes.begin() + static_cast<long>(i));
            } else {
                i++;
            }
        }
    }
}
