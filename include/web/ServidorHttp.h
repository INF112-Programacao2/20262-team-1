#ifndef SERVIDOR_HTTP_H
#define SERVIDOR_HTTP_H

#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

/**
 * @file ServidorHttp.h
 * @brief Servidor HTTP/1.1 simples, sem bibliotecas externas.
 *
 * Funciona no Windows (Winsock) e no Linux (sockets POSIX).
 * Atende uma requisição por vez, o que é suficiente para uso local pelo navegador.
 */

/// Dados de uma requisição recebida
struct RequisicaoHttp {
    std::string metodo;                          ///< GET, POST, PUT, DELETE
    std::string caminho;                         ///< ex.: /api/pacientes/3
    std::map<std::string, std::string> cabecalhos;   ///< chaves em minúsculo
    std::map<std::string, std::string> parametros;   ///< partes {id} da rota
    std::string corpo;

    std::string cabecalho(const std::string& nome) const;
    int parametroInt(const std::string& nome) const;
};

/// Resposta que o tratador da rota devolve
struct RespostaHttp {
    int status = 200;
    std::string tipoConteudo = "application/json; charset=utf-8";
    std::string corpo;
};


class ServidorHttp {
public:
    using Tratador = std::function<RespostaHttp(const RequisicaoHttp&)>;

private:
    struct Rota {
        std::string metodo;
        std::vector<std::string> partes;   // "pacientes", "{id}", ...
        Tratador tratador;
    };

    int m_porta;
    std::string m_pastaEstatica;
    bool m_aceitarRede;   ///< false: só este computador; true: qualquer computador da rede
    std::vector<Rota> m_rotas;

    static std::vector<std::string> dividirCaminho(const std::string& caminho);
    bool rotaCorresponde(const Rota& rota, const std::vector<std::string>& partes,
                         std::map<std::string, std::string>& parametros) const;

    RespostaHttp despachar(RequisicaoHttp& requisicao) const;
    RespostaHttp servirArquivo(const std::string& caminho) const;
    static std::string tipoPorExtensao(const std::string& caminho);
    static std::string textoStatus(int status);
    static std::vector<std::string> enderecosLocais();

public:
    /// @param pastaEstatica pasta com index.html, css e js (ex.: "web")
    /// @param aceitarRede se true, outros computadores da rede também podem acessar
    ServidorHttp(int porta, const std::string& pastaEstatica, bool aceitarRede = false);

    void registrar(const std::string& metodo, const std::string& padrao, Tratador tratador);

    /// Bloqueia atendendo requisições até o programa ser encerrado (Ctrl+C)
    void iniciar();
};

#endif
