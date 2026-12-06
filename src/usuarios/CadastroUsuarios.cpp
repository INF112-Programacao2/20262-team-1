#include "CadastroUsuarios.h"
#include "AcessoNegadoException.h"
#include "ControleAcesso.h"
#include "Usuario.h"

#include <iostream>
#include <stdexcept>

CadastroUsuarios::~CadastroUsuarios() {
    for (Usuario* usuario : m_usuarios) {
        delete usuario;
    }
}

// A ordem importa: primeiro a permissao, depois os dados
void CadastroUsuarios::cadastrar(Usuario* usuario, Usuario* responsavel, ControleAcesso* acesso) {
    if (usuario == nullptr) {
        throw std::invalid_argument("Usuario nulo nao pode ser cadastrado.");
    }
    if (acesso != nullptr && !acesso->podeCadastrarUsuario(responsavel)) {
        delete usuario;
        throw AcessoNegadoException("cadastrar usuario");
    }
    if (buscarPorCpf(usuario->getCpf()) != nullptr) {
        std::string cpf = usuario->getCpf();
        delete usuario;
        throw std::invalid_argument("CPF ja cadastrado: " + cpf);
    }
    m_usuarios.push_back(usuario);
}

Usuario* CadastroUsuarios::buscarPorCpf(const std::string& cpf) const {
    for (Usuario* usuario : m_usuarios) {
        if (usuario->getCpf() == cpf) {
            return usuario;
        }
    }
    return nullptr;
}

Usuario* CadastroUsuarios::buscarPorId(int id) const {
    for (Usuario* usuario : m_usuarios) {
        if (usuario->getId() == id) {
            return usuario;
        }
    }
    return nullptr;
}

bool CadastroUsuarios::remover(int id) {
    for (size_t i = 0; i < m_usuarios.size(); i++) {
        if (m_usuarios[i]->getId() == id) {
            delete m_usuarios[i];
            m_usuarios.erase(m_usuarios.begin() + i);
            return true;
        }
    }
    return false;
}

int CadastroUsuarios::getQuantidade() const {
    return static_cast<int>(m_usuarios.size());
}

void CadastroUsuarios::listar() const {
    for (Usuario* usuario : m_usuarios) {
        usuario->visualizarDados();
    }
}