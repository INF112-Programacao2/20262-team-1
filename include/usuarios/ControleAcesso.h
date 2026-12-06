#ifndef CONTROLEACESSO_H
#define CONTROLEACESSO_H

#include <string>

class Usuario;

// Diz o que cada tipo de usuario pode fazer no sistema
// Nao guarda nada, so olha o tipo real do usuario recebido
class ControleAcesso {
public:
    bool podeGerenciarSetores(Usuario* usuario) const;               // administrador
    bool podeCadastrarUsuario(Usuario* usuario) const;               // administrador
    bool podeGerenciarFila(Usuario* usuario) const;                  // atendente
    bool podeRealizarAtendimento(Usuario* usuario) const;            // profissional de saude
    bool podeFinalizarAtendimento(Usuario* usuario) const;           // profissional de saude
    bool podeVisualizarProprioAtendimento(Usuario* usuario) const;   // paciente

    // Lanca AcessoNegadoException se a permissao for false, o texto diz o que foi tentado
    // Uso: acesso.exigirPermissao(acesso.podeGerenciarFila(u), "gerenciar a fila");
    void exigirPermissao(bool permitido, const std::string& acao) const;
};

#endif