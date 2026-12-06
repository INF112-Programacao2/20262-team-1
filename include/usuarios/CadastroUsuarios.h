#ifndef CADASTROUSUARIOS_H
#define CADASTROUSUARIOS_H

#include <string>
#include <vector>

class Usuario;
class ControleAcesso;

// Guarda todos os usuarios do sistema e nao deixa repetir cpf
// E dona dos usuarios: o destrutor apaga todos (igual o Hospital faz com os setores)
class CadastroUsuarios {
private:
    std::vector<Usuario*> m_usuarios;

public:
    ~CadastroUsuarios();

    // Passe um objeto criado com new, o cadastro passa a ser dono dele
    // Se der erro o cadastro apaga o objeto, entao nao precisa dar delete
    // Lanca invalid_argument se for nulo ou se o cpf ja estiver cadastrado
    // Se passar o ControleAcesso, so quem pode cadastrar usuario consegue (senao AcessoNegadoException)
    void cadastrar(Usuario* usuario, Usuario* responsavel = nullptr,
                   ControleAcesso* acesso = nullptr);

    // nullptr se nao achar
    Usuario* buscarPorCpf(const std::string& cpf) const;
    Usuario* buscarPorId(int id) const;

    // Apaga o usuario, false se nao existir
    bool remover(int id);

    int getQuantidade() const;
    void listar() const;
};

#endif