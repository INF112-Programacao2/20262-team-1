#ifndef ACESSONEGADOEXCEPTION_H
#define ACESSONEGADOEXCEPTION_H

#include <stdexcept>
#include <string>

// Erro lancado quando um usuario tenta fazer algo que o tipo dele nao pode
// Herda de runtime_error, entao quem quiser pode capturar so como std::exception
class AcessoNegadoException : public std::runtime_error {
public:
    explicit AcessoNegadoException(const std::string& acao)
        : std::runtime_error("Acesso negado: " + acao) {}
};

#endif