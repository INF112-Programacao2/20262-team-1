#include "../include/Repositorio.h"
#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <utility>

Repositorio::Repositorio(const std::string& caminho) {
    m_conexao= nullptr;
    m_caminhoArquivoBD = caminho;

    conectar();
    if (!criarTabelas()) {
        const std::string erro = sqlite3_errmsg(m_conexao);
        desconectar();
        throw std::runtime_error("Erro ao criar as tabelas do banco: " + erro);
    }
}

Repositorio::~Repositorio() {
    desconectar();
}

bool Repositorio::conectar() {
    int resultado = sqlite3_open(
        m_caminhoArquivoBD.c_str(),
        &m_conexao
    );

    if (resultado != SQLITE_OK) {
        const std::string erro = m_conexao != nullptr
            ? sqlite3_errmsg(m_conexao)
            : sqlite3_errstr(resultado);
        desconectar();
        throw std::runtime_error("Erro ao conectar ao banco: " + erro);
    }
    if (!executarSQL("PRAGMA foreign_keys = ON;")) {
        const std::string erro = sqlite3_errmsg(m_conexao);
        desconectar();
        throw std::runtime_error("Erro ao configurar o banco: " + erro);
    }
    

    return true;
}

void Repositorio::desconectar() {
    if (m_conexao!= nullptr) {
        sqlite3_close(m_conexao);
        m_conexao= nullptr;
    }
}

bool Repositorio::executarSQL(const std::string& sql) {
    if (m_conexao == nullptr) return false;

    char* erro = nullptr;

    int resultado = sqlite3_exec(
        m_conexao,
        sql.c_str(),
        nullptr,
        nullptr,
        &erro
    );

    if (resultado != SQLITE_OK) {
        std::cerr << "Erro SQL: "
                  << (erro ? erro : "desconhecido") << "\n";
        sqlite3_free(erro);
        return false;
    }

    return true;
}

std::optional<Repositorio::ResultadoConsulta> Repositorio::consultar(
    const std::string& sql, const std::vector<Parametro>& parametros) {
    if (m_conexao == nullptr) {
        std::cerr << "Erro SQL: banco nao conectado\n";
        return std::nullopt;
    }

    sqlite3_stmt* stmt = nullptr;
    int resultado = sqlite3_prepare_v2(
        m_conexao,
        sql.c_str(),
        -1,
        &stmt,
        nullptr
    );
    if (resultado != SQLITE_OK) {
        std::cerr << "Erro SQL: " << sqlite3_errmsg(m_conexao) << '\n';
        if (stmt != nullptr) sqlite3_finalize(stmt);
        return std::nullopt;
    }
    if (stmt == nullptr) {
        std::cerr << "Erro SQL: consulta vazia\n";
        return std::nullopt;
    }
    if (!sqlite3_stmt_readonly(stmt)) {
        std::cerr << "Erro SQL: consultar aceita apenas comandos somente leitura\n";
        sqlite3_finalize(stmt);
        return std::nullopt;
    }
    if (sqlite3_bind_parameter_count(stmt) !=
        static_cast<int>(parametros.size())) {
        std::cerr << "Erro SQL: quantidade de parametros incorreta\n";
        sqlite3_finalize(stmt);
        return std::nullopt;
    }

    for (int i = 0; i < static_cast<int>(parametros.size()); ++i) {
        const Parametro& parametro = parametros[i];
        if (std::holds_alternative<std::nullptr_t>(parametro)) {
            resultado = sqlite3_bind_null(stmt, i + 1);
        } else if (std::holds_alternative<int>(parametro)) {
            resultado = sqlite3_bind_int(
                stmt, i + 1, std::get<int>(parametro));
        } else if (std::holds_alternative<double>(parametro)) {
            resultado = sqlite3_bind_double(
                stmt, i + 1, std::get<double>(parametro));
        } else if (std::holds_alternative<bool>(parametro)) {
            resultado = sqlite3_bind_int(
                stmt, i + 1, std::get<bool>(parametro) ? 1 : 0);
        } else {
            const std::string& valor = std::get<std::string>(parametro);
            resultado = sqlite3_bind_text(
                stmt, i + 1, valor.c_str(), -1, SQLITE_TRANSIENT);
        }
        if (resultado != SQLITE_OK) {
            std::cerr << "Erro SQL: " << sqlite3_errmsg(m_conexao) << '\n';
            sqlite3_finalize(stmt);
            return std::nullopt;
        }
    }

    ResultadoConsulta linhas;
    while ((resultado = sqlite3_step(stmt)) == SQLITE_ROW) {
        LinhaConsulta linha;
        const int quantidadeColunas = sqlite3_column_count(stmt);
        for (int i = 0; i < quantidadeColunas; ++i) {
            if (sqlite3_column_type(stmt, i) == SQLITE_NULL) {
                linha.emplace_back(std::nullopt);
                continue;
            }

            const unsigned char* texto = sqlite3_column_text(stmt, i);
            const int tamanho = sqlite3_column_bytes(stmt, i);
            if (texto == nullptr) {
                std::cerr << "Erro SQL: " << sqlite3_errmsg(m_conexao) << '\n';
                sqlite3_finalize(stmt);
                return std::nullopt;
            }
            linha.emplace_back(std::string(
                reinterpret_cast<const char*>(texto),
                static_cast<std::size_t>(tamanho)));
        }
        linhas.push_back(std::move(linha));
    }

    if (resultado != SQLITE_DONE) {
        std::cerr << "Erro SQL: " << sqlite3_errmsg(m_conexao) << '\n';
        sqlite3_finalize(stmt);
        return std::nullopt;
    }

    sqlite3_finalize(stmt);
    return linhas;
}

bool Repositorio::criarTabelas() {
    const char* comandos[] = {

        // PACIENTE: herda Usuario
        R"(
            CREATE TABLE IF NOT EXISTS Paciente (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                cpf TEXT UNIQUE NOT NULL,
                dataNascimento TEXT,
                idade INTEGER,
                telefone TEXT,
                email TEXT,
                login TEXT,
                senhaHash TEXT,
                ativo INTEGER NOT NULL DEFAULT 1,
                prioridade INTEGER NOT NULL
            );
        )",

        // ACOMPANHANTE: herda Usuario
        R"(
            CREATE TABLE IF NOT EXISTS Acompanhante (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                cpf TEXT UNIQUE NOT NULL,
                dataNascimento TEXT,
                idade INTEGER,
                telefone TEXT,
                email TEXT,
                login TEXT,
                senhaHash TEXT,
                ativo INTEGER NOT NULL DEFAULT 1,
                parentesco TEXT,
                paciente_id INTEGER,
                autorizado INTEGER NOT NULL DEFAULT 0,
                FOREIGN KEY (paciente_id) REFERENCES Paciente(id)
            );
        )",

        // ATENDENTE: herda Funcionario e Usuario
        R"(
            CREATE TABLE IF NOT EXISTS Atendente (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                cpf TEXT UNIQUE NOT NULL,
                dataNascimento TEXT,
                idade INTEGER,
                telefone TEXT,
                email TEXT,
                login TEXT,
                senhaHash TEXT,
                ativo INTEGER NOT NULL DEFAULT 1,
                escala TEXT,
                setor_id INTEGER,
                FOREIGN KEY (setor_id) REFERENCES Setor(id)
            );
        )",

        // ADMINISTRADOR: herda Funcionario e Usuario
        R"(
            CREATE TABLE IF NOT EXISTS Administrador (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                cpf TEXT UNIQUE NOT NULL,
                dataNascimento TEXT,
                idade INTEGER,
                telefone TEXT,
                email TEXT,
                login TEXT,
                senhaHash TEXT,
                ativo INTEGER NOT NULL DEFAULT 1,
                escala TEXT,
                setor_id INTEGER,
                FOREIGN KEY (setor_id) REFERENCES Setor(id)
            );
        )",

        // PROFISSIONALSAUDE
        R"(
            CREATE TABLE IF NOT EXISTS ProfissionalSaude (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                cpf TEXT UNIQUE NOT NULL,
                dataNascimento TEXT,
                idade INTEGER,
                telefone TEXT,
                email TEXT,
                login TEXT,
                senhaHash TEXT,
                ativo INTEGER NOT NULL DEFAULT 1,
                escala TEXT,
                registroProfissional TEXT,
                especialidade_id INTEGER,
                setor_id INTEGER,
                FOREIGN KEY (especialidade_id) REFERENCES Especialidade(id),
                FOREIGN KEY (setor_id) REFERENCES Setor(id)
            );
        )",

        // ESPECIALIDADE
        R"(
            CREATE TABLE IF NOT EXISTS Especialidade (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                descricao TEXT
            );
        )",

        // MEDICO: herda ProfissionalSaude, Funcionario e Usuario
        R"(
            CREATE TABLE IF NOT EXISTS Medico (
                id INTEGER PRIMARY KEY,
                FOREIGN KEY (id) REFERENCES ProfissionalSaude(id)
            );
        )",

        // ENFERMEIRO: herda ProfissionalSaude, Funcionario e Usuario
        R"(
            CREATE TABLE IF NOT EXISTS Enfermeiro (
                id INTEGER PRIMARY KEY,
                FOREIGN KEY (id) REFERENCES ProfissionalSaude(id)
            );
        )",

        // HOSPITAL
        R"(
            CREATE TABLE IF NOT EXISTS Hospital (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                endereco TEXT
            );
        )",

        // SETOR
        R"(
            CREATE TABLE IF NOT EXISTS Setor (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                descricao TEXT,
                complexidade INTEGER NOT NULL DEFAULT 2,
                capacidadeMaxima INTEGER,
                hospital_id INTEGER,
                FOREIGN KEY (hospital_id) REFERENCES Hospital(id)
            );
        )",

        // RELAÇÃO N:N ENTRE SETOR E ESPECIALIDADE
        R"(
            CREATE TABLE IF NOT EXISTS SetorEspecialidade (
                setor_id INTEGER,
                especialidade_id INTEGER,
                PRIMARY KEY (setor_id, especialidade_id),
                FOREIGN KEY (setor_id) REFERENCES Setor(id),
                FOREIGN KEY (especialidade_id) REFERENCES Especialidade(id)
            );
        )",

        // LEITO
        R"(
            CREATE TABLE IF NOT EXISTS Leito (
                id INTEGER PRIMARY KEY,
                status TEXT NOT NULL,
                paciente_id INTEGER,
                setor_id INTEGER,
                FOREIGN KEY (paciente_id) REFERENCES Paciente(id),
                FOREIGN KEY (setor_id) REFERENCES Setor(id)
            );
        )",

        // ATENDIMENTO
        R"(
            CREATE TABLE IF NOT EXISTS Atendimento (
                id INTEGER PRIMARY KEY,
                data TEXT,
                status TEXT,
                prioridade INTEGER,
                tempoEstimadoMin REAL,
                paciente_id INTEGER NOT NULL,
                setor_id INTEGER,
                FOREIGN KEY (paciente_id) REFERENCES Paciente(id),
                FOREIGN KEY (setor_id) REFERENCES Setor(id)
            );
        )",

        // PROFISSIONAIS QUE PARTICIPAM DE UM ATENDIMENTO
        R"(
            CREATE TABLE IF NOT EXISTS AtendimentoProfissional (
                atendimento_id INTEGER,
                profissional_id INTEGER,
                PRIMARY KEY (atendimento_id, profissional_id),
                FOREIGN KEY (atendimento_id) REFERENCES Atendimento(id),
                FOREIGN KEY (profissional_id) REFERENCES ProfissionalSaude(id)
            );
        )",

        // PROCEDIMENTO
        R"(
            CREATE TABLE IF NOT EXISTS Procedimento (
                id INTEGER PRIMARY KEY,
                nome TEXT,
                descricao TEXT,
                tipo TEXT,
                duracaoMin REAL,
                data TEXT,
                executado INTEGER,
                atendimento_id INTEGER,
                profissional_id INTEGER,
                FOREIGN KEY (atendimento_id) REFERENCES Atendimento(id),
                FOREIGN KEY (profissional_id) REFERENCES ProfissionalSaude(id)
            );
        )",

        // RECURSO HOSPITALAR
        R"(
            CREATE TABLE IF NOT EXISTS RecursoHospitalar (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                descricao TEXT
            );
        )",

        // EQUIPAMENTO
        R"(
            CREATE TABLE IF NOT EXISTS Equipamento (
                id INTEGER PRIMARY KEY,
                status TEXT,
                FOREIGN KEY (id) REFERENCES RecursoHospitalar(id)
            );
        )",

        // MATERIAL
        R"(
            CREATE TABLE IF NOT EXISTS Material (
                id INTEGER PRIMARY KEY,
                unidadeMedida TEXT,
                quantidade REAL,
                FOREIGN KEY (id) REFERENCES RecursoHospitalar(id)
            );
        )",

        // RECURSOS DISPONÍVEIS EM CADA SETOR
        R"(
            CREATE TABLE IF NOT EXISTS SetorRecurso (
                setor_id INTEGER,
                recurso_id INTEGER,
                PRIMARY KEY (setor_id, recurso_id),
                FOREIGN KEY (setor_id) REFERENCES Setor(id),
                FOREIGN KEY (recurso_id) REFERENCES RecursoHospitalar(id)
            );
        )",

        // MEDICAMENTO
        R"(
            CREATE TABLE IF NOT EXISTS Medicamento (
                id INTEGER PRIMARY KEY,
                nome TEXT NOT NULL,
                descricao TEXT
            );
        )",

        // RECEITA MÉDICA
        R"(
            CREATE TABLE IF NOT EXISTS ReceitaMedica (
                id INTEGER PRIMARY KEY,
                data TEXT,
                observacoes TEXT,
                emitida INTEGER NOT NULL DEFAULT 0,
                paciente_id INTEGER,
                medico_id INTEGER,
                atendimento_id INTEGER,
                FOREIGN KEY (paciente_id) REFERENCES Paciente(id),
                FOREIGN KEY (medico_id) REFERENCES Medico(id),
                FOREIGN KEY (atendimento_id) REFERENCES Atendimento(id)
            );
        )",

        // ITENS DE CADA RECEITA
        R"(
            CREATE TABLE IF NOT EXISTS ItemReceita (
                id INTEGER PRIMARY KEY,
                dosagem TEXT,
                quantidade INTEGER,
                descricaoUso TEXT,
                receita_id INTEGER NOT NULL,
                medicamento_id INTEGER NOT NULL,
                FOREIGN KEY (receita_id) REFERENCES ReceitaMedica(id),
                FOREIGN KEY (medicamento_id) REFERENCES Medicamento(id)
            );
        )",

        // FILA DE ATENDIMENTO
        R"(
            CREATE TABLE IF NOT EXISTS FilaAtendimento (
                id INTEGER PRIMARY KEY,
                setor_id INTEGER,
                FOREIGN KEY (setor_id) REFERENCES Setor(id)
            );
        )",

        // PACIENTES EM CADA FILA
        R"(
            CREATE TABLE IF NOT EXISTS ItemFila (
                fila_id INTEGER,
                atendimento_id INTEGER,
                posicao INTEGER,
                PRIMARY KEY (fila_id, atendimento_id),
                FOREIGN KEY (fila_id) REFERENCES FilaAtendimento(id),
                FOREIGN KEY (atendimento_id) REFERENCES Atendimento(id)
            );
        )"
    };

    const int quantidadeComandos =
        sizeof(comandos) / sizeof(comandos[0]);

    for (int i = 0; i < quantidadeComandos; i++) {
        if (!executarSQL(comandos[i])) {
            return false;
        }
    }

    auto colunasAcompanhante = consultar("PRAGMA table_info(Acompanhante)");
    if (!colunasAcompanhante) {
        return false;
    }

    const bool temIdade = std::any_of(
        colunasAcompanhante->begin(), colunasAcompanhante->end(),
        [](const LinhaConsulta& coluna) {
            return coluna.size() > 1 && coluna[1] &&
                   *coluna[1] == "idade";
        });
    if (!temIdade && !executarSQL(
            "ALTER TABLE Acompanhante ADD COLUMN idade INTEGER")) {
        return false;
    }

    return true;
}

bool Repositorio::executarComando(const std::string& sql,
                                  const std::vector<Parametro>& parametros) {
    if (m_conexao == nullptr) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_conexao, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        std::cerr << "Erro SQL: " << sqlite3_errmsg(m_conexao) << '\n';
        return false;
    }

    bool ok = true;
    for (int i = 0; i < static_cast<int>(parametros.size()); ++i) {
        int resultado = SQLITE_OK;
        const Parametro& p = parametros[i];
        if (std::holds_alternative<std::nullptr_t>(p)) resultado = sqlite3_bind_null(stmt, i + 1);
        else if (std::holds_alternative<int>(p)) resultado = sqlite3_bind_int(stmt, i + 1, std::get<int>(p));
        else if (std::holds_alternative<double>(p)) resultado = sqlite3_bind_double(stmt, i + 1, std::get<double>(p));
        else if (std::holds_alternative<bool>(p)) resultado = sqlite3_bind_int(stmt, i + 1, std::get<bool>(p) ? 1 : 0);
        else {
            const std::string& valor = std::get<std::string>(p);
            resultado = sqlite3_bind_text(stmt, i + 1, valor.c_str(), -1, SQLITE_TRANSIENT);
        }
        if (resultado != SQLITE_OK) ok = false;
    }

    if (ok && sqlite3_step(stmt) != SQLITE_DONE) {
        std::cerr << "Erro SQL: " << sqlite3_errmsg(m_conexao) << '\n';
        ok = false;
    }
    sqlite3_finalize(stmt);
    return ok;
}

int Repositorio::executarInsert(const std::string& sql,
                                const std::vector<Parametro>& parametros) {
    if (!executarComando(sql, parametros)) return -1;
    return static_cast<int>(sqlite3_last_insert_rowid(m_conexao));
}

bool Repositorio::existe(const std::string& sql,
                         const std::vector<Parametro>& parametros) {
    if (m_conexao == nullptr) return false;
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(m_conexao, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) return false;
    for (int i = 0; i < static_cast<int>(parametros.size()); ++i) {
        const Parametro& p = parametros[i];
        if (std::holds_alternative<std::nullptr_t>(p)) sqlite3_bind_null(stmt, i + 1);
        else if (std::holds_alternative<int>(p)) sqlite3_bind_int(stmt, i + 1, std::get<int>(p));
        else if (std::holds_alternative<double>(p)) sqlite3_bind_double(stmt, i + 1, std::get<double>(p));
        else if (std::holds_alternative<bool>(p)) sqlite3_bind_int(stmt, i + 1, std::get<bool>(p) ? 1 : 0);
        else {
            const std::string& valor = std::get<std::string>(p);
            sqlite3_bind_text(stmt, i + 1, valor.c_str(), -1, SQLITE_TRANSIENT);
        }
    }
    bool found = sqlite3_step(stmt) == SQLITE_ROW;
    sqlite3_finalize(stmt);
    return found;
}

std::vector<int> Repositorio::buscarIds(const std::string& sql,
                                        const std::vector<Parametro>& parametros) {
    std::vector<int> ids;
    sqlite3_stmt* stmt = nullptr;
    if (m_conexao == nullptr || sqlite3_prepare_v2(m_conexao, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK)
        return ids;
    for (int i = 0; i < static_cast<int>(parametros.size()); ++i) {
        const Parametro& p = parametros[i];
        if (std::holds_alternative<std::nullptr_t>(p)) sqlite3_bind_null(stmt, i + 1);
        else if (std::holds_alternative<int>(p)) sqlite3_bind_int(stmt, i + 1, std::get<int>(p));
        else if (std::holds_alternative<double>(p)) sqlite3_bind_double(stmt, i + 1, std::get<double>(p));
        else if (std::holds_alternative<bool>(p)) sqlite3_bind_int(stmt, i + 1, std::get<bool>(p) ? 1 : 0);
        else {
            const std::string& valor = std::get<std::string>(p);
            sqlite3_bind_text(stmt, i + 1, valor.c_str(), -1, SQLITE_TRANSIENT);
        }
    }
    while (sqlite3_step(stmt) == SQLITE_ROW) ids.push_back(sqlite3_column_int(stmt, 0));
    sqlite3_finalize(stmt);
    return ids;
}

int Repositorio::cadastrarPaciente(const std::string& nome, const std::string& cpf,
    const std::string& dataNascimento, int idade, const std::string& telefone,
    const std::string& email, const std::string& login,
    const std::string& senhaHash, bool ativo, int prioridade) {
    return executarInsert("INSERT INTO Paciente (nome,cpf,dataNascimento,idade,telefone,email,login,senhaHash,ativo,prioridade) VALUES (?,?,?,?,?,?,?,?,?,?)",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, prioridade});
}

bool Repositorio::atualizarPaciente(int id, const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash,
    bool ativo, int prioridade) {
    return executarComando("UPDATE Paciente SET nome=?,cpf=?,dataNascimento=?,idade=?,telefone=?,email=?,login=?,senhaHash=?,ativo=?,prioridade=? WHERE id=?",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, prioridade, id});
}

bool Repositorio::removerPaciente(int id) {
    return executarComando("UPDATE Paciente SET ativo=0 WHERE id=?", {id});
}

int Repositorio::cadastrarAcompanhante(const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento,
    int idade, const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash,
    bool ativo, const std::string& parentesco,
    std::optional<int> pacienteId, bool autorizado) {
    Parametro paciente = pacienteId ? Parametro(*pacienteId) : Parametro(nullptr);
    return executarInsert("INSERT INTO Acompanhante (nome,cpf,dataNascimento,idade,telefone,email,login,senhaHash,ativo,parentesco,paciente_id,autorizado) VALUES (?,?,?,?,?,?,?,?,?,?,?,?)",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, parentesco, paciente, autorizado});
}

bool Repositorio::atualizarAcompanhante(int id, const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash, bool ativo,
    const std::string& parentesco, std::optional<int> pacienteId, bool autorizado) {
    Parametro paciente = pacienteId ? Parametro(*pacienteId) : Parametro(nullptr);
    return executarComando("UPDATE Acompanhante SET nome=?,cpf=?,dataNascimento=?,idade=?,telefone=?,email=?,login=?,senhaHash=?,ativo=?,parentesco=?,paciente_id=?,autorizado=? WHERE id=?",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, parentesco, paciente, autorizado, id});
}

bool Repositorio::removerAcompanhante(int id) {
    return executarComando("UPDATE Acompanhante SET ativo=0 WHERE id=?", {id});
}

int Repositorio::cadastrarAtendente(const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash,
    bool ativo, const std::string& escala, std::optional<int> setorId) {
    Parametro setor = setorId ? Parametro(*setorId) : Parametro(nullptr);
    return executarInsert("INSERT INTO Atendente (nome,cpf,dataNascimento,idade,telefone,email,login,senhaHash,ativo,escala,setor_id) VALUES (?,?,?,?,?,?,?,?,?,?,?)",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, escala, setor});
}

bool Repositorio::atualizarAtendente(int id, const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash,
    bool ativo, const std::string& escala, std::optional<int> setorId) {
    Parametro setor = setorId ? Parametro(*setorId) : Parametro(nullptr);
    return executarComando("UPDATE Atendente SET nome=?,cpf=?,dataNascimento=?,idade=?,telefone=?,email=?,login=?,senhaHash=?,ativo=?,escala=?,setor_id=? WHERE id=?",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, escala, setor, id});
}

bool Repositorio::removerAtendente(int id) {
    return executarComando("UPDATE Atendente SET ativo=0 WHERE id=?", {id});
}

int Repositorio::cadastrarAdministrador(const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash,
    bool ativo, const std::string& escala, std::optional<int> setorId) {
    Parametro setor = setorId ? Parametro(*setorId) : Parametro(nullptr);
    return executarInsert("INSERT INTO Administrador (nome,cpf,dataNascimento,idade,telefone,email,login,senhaHash,ativo,escala,setor_id) VALUES (?,?,?,?,?,?,?,?,?,?,?)",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, escala, setor});
}

bool Repositorio::atualizarAdministrador(int id, const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash,
    bool ativo, const std::string& escala, std::optional<int> setorId) {
    Parametro setor = setorId ? Parametro(*setorId) : Parametro(nullptr);
    return executarComando("UPDATE Administrador SET nome=?,cpf=?,dataNascimento=?,idade=?,telefone=?,email=?,login=?,senhaHash=?,ativo=?,escala=?,setor_id=? WHERE id=?",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, escala, setor, id});
}

bool Repositorio::removerAdministrador(int id) {
    return executarComando("UPDATE Administrador SET ativo=0 WHERE id=?", {id});
}

int Repositorio::cadastrarProfissionalSaude(const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash, bool ativo,
    const std::string& escala, const std::string& registroProfissional,
    std::optional<int> especialidadeId, std::optional<int> setorId) {
    Parametro especialidade = especialidadeId ? Parametro(*especialidadeId) : Parametro(nullptr);
    Parametro setor = setorId ? Parametro(*setorId) : Parametro(nullptr);
    return executarInsert("INSERT INTO ProfissionalSaude (nome,cpf,dataNascimento,idade,telefone,email,login,senhaHash,ativo,escala,registroProfissional,especialidade_id,setor_id) VALUES (?,?,?,?,?,?,?,?,?,?,?,?,?)",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, escala, registroProfissional, especialidade, setor});
}

bool Repositorio::atualizarProfissionalSaude(int id,
    const std::string& nome, const std::string& cpf,
    const std::string& dataNascimento, int idade, const std::string& telefone,
    const std::string& email, const std::string& login,
    const std::string& senhaHash, bool ativo, const std::string& escala,
    const std::string& registroProfissional, std::optional<int> especialidadeId,
    std::optional<int> setorId) {
    Parametro especialidade = especialidadeId ? Parametro(*especialidadeId) : Parametro(nullptr);
    Parametro setor = setorId ? Parametro(*setorId) : Parametro(nullptr);
    return executarComando("UPDATE ProfissionalSaude SET nome=?,cpf=?,dataNascimento=?,idade=?,telefone=?,email=?,login=?,senhaHash=?,ativo=?,escala=?,registroProfissional=?,especialidade_id=?,setor_id=? WHERE id=?",
        {nome, cpf, dataNascimento, idade, telefone, email, login, senhaHash, ativo, escala, registroProfissional, especialidade, setor, id});
}

bool Repositorio::removerProfissionalSaude(int id) {
    return executarComando("UPDATE ProfissionalSaude SET ativo=0 WHERE id=?", {id});
}

int Repositorio::cadastrarMedicoCompleto(const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash, bool ativo,
    const std::string& escala, const std::string& registroProfissional,
    std::optional<int> especialidadeId, std::optional<int> setorId) {
    if (!executarSQL("BEGIN TRANSACTION;")) return -1;
    int profissionalId = cadastrarProfissionalSaude(nome, cpf, dataNascimento, idade,
        telefone, email, login, senhaHash, ativo, escala,
        registroProfissional, especialidadeId, setorId);
    if (profissionalId < 0 || !cadastrarMedico(profissionalId)) {
        executarSQL("ROLLBACK;");
        return -1;
    }
    if (!executarSQL("COMMIT;")) {
        executarSQL("ROLLBACK;");
        return -1;
    }
    return profissionalId;
}

int Repositorio::cadastrarEnfermeiroCompleto(const std::string& nome,
    const std::string& cpf, const std::string& dataNascimento, int idade,
    const std::string& telefone, const std::string& email,
    const std::string& login, const std::string& senhaHash, bool ativo,
    const std::string& escala, const std::string& registroProfissional,
    std::optional<int> especialidadeId, std::optional<int> setorId) {
    if (!executarSQL("BEGIN TRANSACTION;")) return -1;
    int profissionalId = cadastrarProfissionalSaude(nome, cpf, dataNascimento, idade,
        telefone, email, login, senhaHash, ativo, escala,
        registroProfissional, especialidadeId, setorId);
    if (profissionalId < 0 || !cadastrarEnfermeiro(profissionalId)) {
        executarSQL("ROLLBACK;");
        return -1;
    }
    if (!executarSQL("COMMIT;")) {
        executarSQL("ROLLBACK;");
        return -1;
    }
    return profissionalId;
}

bool Repositorio::cadastrarMedico(int profissionalId) {
    return executarComando("INSERT INTO Medico (id) VALUES (?)", {profissionalId});
}

bool Repositorio::removerMedico(int profissionalId) {
    return executarComando("DELETE FROM Medico WHERE id=?", {profissionalId});
}

bool Repositorio::cadastrarEnfermeiro(int profissionalId) {
    return executarComando("INSERT INTO Enfermeiro (id) VALUES (?)", {profissionalId});
}

bool Repositorio::removerEnfermeiro(int profissionalId) {
    return executarComando("DELETE FROM Enfermeiro WHERE id=?", {profissionalId});
}

int Repositorio::cadastrarEspecialidade(const std::string& nome, const std::string& descricao) {
    return executarInsert("INSERT INTO Especialidade (nome,descricao) VALUES (?,?)", {nome, descricao});
}
bool Repositorio::atualizarEspecialidade(int id, const std::string& nome, const std::string& descricao) {
    return executarComando("UPDATE Especialidade SET nome=?,descricao=? WHERE id=?", {nome, descricao, id});
}
bool Repositorio::removerEspecialidade(int id) {
    if (existe("SELECT 1 FROM SetorEspecialidade WHERE especialidade_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM ProfissionalSaude WHERE especialidade_id=? LIMIT 1", {id})) return false;
    return executarComando("DELETE FROM Especialidade WHERE id=?", {id});
}

int Repositorio::cadastrarHospital(const std::string& nome, const std::string& endereco) {
    return executarInsert("INSERT INTO Hospital (nome,endereco) VALUES (?,?)", {nome, endereco});
}
bool Repositorio::atualizarHospital(int id, const std::string& nome, const std::string& endereco) {
    return executarComando("UPDATE Hospital SET nome=?,endereco=? WHERE id=?", {nome, endereco, id});
}
bool Repositorio::removerHospital(int id) {
    if (existe("SELECT 1 FROM Setor WHERE hospital_id=? LIMIT 1", {id})) return false;
    return executarComando("DELETE FROM Hospital WHERE id=?", {id});
}

int Repositorio::cadastrarSetor(const std::string& nome, const std::string& descricao,
                                NivelComplexidade complexidade,
                                int capacidadeMaxima, int hospitalId) {
    return executarInsert("INSERT INTO Setor (nome,descricao,complexidade,capacidadeMaxima,hospital_id) VALUES (?,?,?,?,?)",
                          {nome, descricao, static_cast<int>(complexidade), capacidadeMaxima, hospitalId});
}
bool Repositorio::atualizarSetor(int id, const std::string& nome,
    const std::string& descricao, NivelComplexidade complexidade,
    int capacidadeMaxima, int hospitalId) {
    return executarComando("UPDATE Setor SET nome=?,descricao=?,complexidade=?,capacidadeMaxima=?,hospital_id=? WHERE id=?",
                           {nome, descricao, static_cast<int>(complexidade), capacidadeMaxima, hospitalId, id});
}
bool Repositorio::removerSetor(int id) {
    if (existe("SELECT 1 FROM Leito WHERE setor_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM Atendente WHERE setor_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM Administrador WHERE setor_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM ProfissionalSaude WHERE setor_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM Atendimento WHERE setor_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM FilaAtendimento WHERE setor_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM SetorEspecialidade WHERE setor_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM SetorRecurso WHERE setor_id=? LIMIT 1", {id})) return false;
    return executarComando("DELETE FROM Setor WHERE id=?", {id});
}
bool Repositorio::cadastrarSetorEspecialidade(int setorId, int especialidadeId) {
    return executarComando("INSERT INTO SetorEspecialidade (setor_id,especialidade_id) VALUES (?,?)", {setorId, especialidadeId});
}
bool Repositorio::removerSetorEspecialidade(int setorId, int especialidadeId) {
    return executarComando("DELETE FROM SetorEspecialidade WHERE setor_id=? AND especialidade_id=?", {setorId, especialidadeId});
}

int Repositorio::cadastrarLeito(const std::string& status,
                                std::optional<int> pacienteId, int setorId) {
    Parametro paciente = pacienteId ? Parametro(*pacienteId) : Parametro(nullptr);
    return executarInsert("INSERT INTO Leito (status,paciente_id,setor_id) VALUES (?,?,?)", {status, paciente, setorId});
}
bool Repositorio::atualizarLeito(int id, const std::string& status,
                                 std::optional<int> pacienteId, int setorId) {
    Parametro paciente = pacienteId ? Parametro(*pacienteId) : Parametro(nullptr);
    return executarComando("UPDATE Leito SET status=?,paciente_id=?,setor_id=? WHERE id=?", {status, paciente, setorId, id});
}
bool Repositorio::removerLeito(int id) {
    return executarComando("DELETE FROM Leito WHERE id=?", {id});
}

int Repositorio::cadastrarAtendimento(const std::string& data, const std::string& status,
    int prioridade, double tempoEstimadoMin, int pacienteId, int setorId) {
    return executarInsert("INSERT INTO Atendimento (data,status,prioridade,tempoEstimadoMin,paciente_id,setor_id) VALUES (?,?,?,?,?,?)",
                         {data, status, prioridade, tempoEstimadoMin, pacienteId, setorId});
}
bool Repositorio::atualizarAtendimento(int id, const std::string& data,
    const std::string& status, int prioridade, double tempoEstimadoMin,
    int pacienteId, int setorId) {
    return executarComando("UPDATE Atendimento SET data=?,status=?,prioridade=?,tempoEstimadoMin=?,paciente_id=?,setor_id=? WHERE id=?",
                           {data, status, prioridade, tempoEstimadoMin, pacienteId, setorId, id});
}
bool Repositorio::removerAtendimento(int id) {
    if (existe("SELECT 1 FROM Procedimento WHERE atendimento_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM ReceitaMedica WHERE atendimento_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM AtendimentoProfissional WHERE atendimento_id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM ItemFila WHERE atendimento_id=? LIMIT 1", {id})) return false;
    return executarComando("DELETE FROM Atendimento WHERE id=?", {id});
}
bool Repositorio::cadastrarAtendimentoProfissional(int atendimentoId, int profissionalId) {
    return executarComando("INSERT INTO AtendimentoProfissional (atendimento_id,profissional_id) VALUES (?,?)", {atendimentoId, profissionalId});
}
bool Repositorio::removerAtendimentoProfissional(int atendimentoId, int profissionalId) {
    return executarComando("DELETE FROM AtendimentoProfissional WHERE atendimento_id=? AND profissional_id=?", {atendimentoId, profissionalId});
}

int Repositorio::cadastrarProcedimento(const std::string& nome, const std::string& descricao,
    const std::string& tipo, double duracaoMin, const std::string& data,
    bool executado, int atendimentoId, std::optional<int> profissionalId) {
    Parametro profissional = profissionalId
        ? Parametro(*profissionalId)
        : Parametro(nullptr);
    return executarInsert("INSERT INTO Procedimento (nome,descricao,tipo,duracaoMin,data,executado,atendimento_id,profissional_id) VALUES (?,?,?,?,?,?,?,?)",
                          {nome, descricao, tipo, duracaoMin, data, executado, atendimentoId, profissional});
}
bool Repositorio::atualizarProcedimento(int id, const std::string& nome,
    const std::string& descricao, const std::string& tipo,
    double duracaoMin, const std::string& data, bool executado, int atendimentoId,
    std::optional<int> profissionalId) {
    Parametro profissional = profissionalId
        ? Parametro(*profissionalId)
        : Parametro(nullptr);
    return executarComando("UPDATE Procedimento SET nome=?,descricao=?,tipo=?,duracaoMin=?,data=?,executado=?,atendimento_id=?,profissional_id=? WHERE id=?",
                           {nome, descricao, tipo, duracaoMin, data, executado, atendimentoId, profissional, id});
}
bool Repositorio::removerProcedimento(int id) {
    return executarComando("DELETE FROM Procedimento WHERE id=?", {id});
}

int Repositorio::cadastrarRecursoHospitalar(const std::string& nome, const std::string& descricao) {
    return executarInsert("INSERT INTO RecursoHospitalar (nome,descricao) VALUES (?,?)", {nome, descricao});
}
bool Repositorio::atualizarRecursoHospitalar(int id, const std::string& nome, const std::string& descricao) {
    return executarComando("UPDATE RecursoHospitalar SET nome=?,descricao=? WHERE id=?", {nome, descricao, id});
}
bool Repositorio::removerRecursoHospitalar(int id) {
    if (existe("SELECT 1 FROM Equipamento WHERE id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM Material WHERE id=? LIMIT 1", {id}) ||
        existe("SELECT 1 FROM SetorRecurso WHERE recurso_id=? LIMIT 1", {id})) return false;
    return executarComando("DELETE FROM RecursoHospitalar WHERE id=?", {id});
}
bool Repositorio::cadastrarEquipamento(int recursoId, const std::string& status) {
    return executarComando("INSERT INTO Equipamento (id,status) VALUES (?,?)", {recursoId, status});
}
bool Repositorio::atualizarEquipamento(int recursoId, const std::string& status) {
    return executarComando("UPDATE Equipamento SET status=? WHERE id=?", {status, recursoId});
}
bool Repositorio::removerEquipamento(int recursoId) {
    return executarComando("DELETE FROM Equipamento WHERE id=?", {recursoId});
}
bool Repositorio::cadastrarMaterial(int recursoId, const std::string& unidadeMedida, double quantidade) {
    return executarComando("INSERT INTO Material (id,unidadeMedida,quantidade) VALUES (?,?,?)", {recursoId, unidadeMedida, quantidade});
}
bool Repositorio::atualizarMaterial(int recursoId, const std::string& unidadeMedida, double quantidade) {
    return executarComando("UPDATE Material SET unidadeMedida=?,quantidade=? WHERE id=?", {unidadeMedida, quantidade, recursoId});
}
bool Repositorio::removerMaterial(int recursoId) {
    return executarComando("DELETE FROM Material WHERE id=?", {recursoId});
}
bool Repositorio::cadastrarSetorRecurso(int setorId, int recursoId) {
    return executarComando("INSERT INTO SetorRecurso (setor_id,recurso_id) VALUES (?,?)", {setorId, recursoId});
}
bool Repositorio::removerSetorRecurso(int setorId, int recursoId) {
    return executarComando("DELETE FROM SetorRecurso WHERE setor_id=? AND recurso_id=?", {setorId, recursoId});
}

int Repositorio::cadastrarMedicamento(const std::string& nome, const std::string& descricao) {
    return executarInsert("INSERT INTO Medicamento (nome,descricao) VALUES (?,?)", {nome, descricao});
}
bool Repositorio::atualizarMedicamento(int id, const std::string& nome, const std::string& descricao) {
    return executarComando("UPDATE Medicamento SET nome=?,descricao=? WHERE id=?", {nome, descricao, id});
}
bool Repositorio::removerMedicamento(int id) {
    if (existe("SELECT 1 FROM ItemReceita WHERE medicamento_id=? LIMIT 1", {id})) return false;
    return executarComando("DELETE FROM Medicamento WHERE id=?", {id});
}

int Repositorio::cadastrarReceitaMedica(const std::string& data,
    const std::string& observacoes, bool emitida, int pacienteId, int medicoId,
    std::optional<int> atendimentoId) {
    Parametro atendimento = atendimentoId
        ? Parametro(*atendimentoId)
        : Parametro(nullptr);
    return executarInsert("INSERT INTO ReceitaMedica (data,observacoes,emitida,paciente_id,medico_id,atendimento_id) VALUES (?,?,?,?,?,?)",
                          {data, observacoes, emitida, pacienteId, medicoId, atendimento});
}
bool Repositorio::atualizarReceitaMedica(int id, const std::string& data,
    const std::string& observacoes, bool emitida, int pacienteId, int medicoId,
    std::optional<int> atendimentoId) {
    Parametro atendimento = atendimentoId
        ? Parametro(*atendimentoId)
        : Parametro(nullptr);
    return executarComando("UPDATE ReceitaMedica SET data=?,observacoes=?,emitida=?,paciente_id=?,medico_id=?,atendimento_id=? WHERE id=?",
                           {data, observacoes, emitida, pacienteId, medicoId, atendimento, id});
}
bool Repositorio::removerReceitaMedica(int id) {
    if (existe("SELECT 1 FROM ItemReceita WHERE receita_id=? LIMIT 1", {id})) return false;
    return executarComando("DELETE FROM ReceitaMedica WHERE id=?", {id});
}

int Repositorio::cadastrarItemReceita(const std::string& dosagem, int quantidade,
    const std::string& descricaoUso, int receitaId, int medicamentoId) {
    return executarInsert("INSERT INTO ItemReceita (dosagem,quantidade,descricaoUso,receita_id,medicamento_id) VALUES (?,?,?,?,?)",
                          {dosagem, quantidade, descricaoUso, receitaId, medicamentoId});
}
bool Repositorio::atualizarItemReceita(int id, const std::string& dosagem,
    int quantidade, const std::string& descricaoUso, int receitaId, int medicamentoId) {
    return executarComando("UPDATE ItemReceita SET dosagem=?,quantidade=?,descricaoUso=?,receita_id=?,medicamento_id=? WHERE id=?",
                           {dosagem, quantidade, descricaoUso, receitaId, medicamentoId, id});
}
bool Repositorio::removerItemReceita(int id) {
    return executarComando("DELETE FROM ItemReceita WHERE id=?", {id});
}

int Repositorio::cadastrarFilaAtendimento(int setorId) {
    return executarInsert("INSERT INTO FilaAtendimento (setor_id) VALUES (?)", {setorId});
}
bool Repositorio::atualizarFilaAtendimento(int filaId, int setorId) {
    return executarComando("UPDATE FilaAtendimento SET setor_id=? WHERE id=?", {setorId, filaId});
}
bool Repositorio::removerFilaAtendimento(int filaId) {
    if (existe("SELECT 1 FROM ItemFila WHERE fila_id=? LIMIT 1", {filaId})) return false;
    return executarComando("DELETE FROM FilaAtendimento WHERE id=?", {filaId});
}
bool Repositorio::cadastrarItemFila(int filaId, int atendimentoId, int posicao) {
    return executarComando("INSERT INTO ItemFila (fila_id,atendimento_id,posicao) VALUES (?,?,?)", {filaId, atendimentoId, posicao});
}
bool Repositorio::atualizarItemFila(int filaId, int atendimentoId, int novaPosicao) {
    return executarComando("UPDATE ItemFila SET posicao=? WHERE fila_id=? AND atendimento_id=?", {novaPosicao, filaId, atendimentoId});
}
bool Repositorio::removerItemFila(int filaId, int atendimentoId) {
    return executarComando("DELETE FROM ItemFila WHERE fila_id=? AND atendimento_id=?", {filaId, atendimentoId});
}

std::vector<int> Repositorio::buscar(Entidade entidade,
                                     const FiltrosBusca& filtros) {
    std::string sql;
    std::vector<Parametro> parametros;

    switch (entidade) {
        case Entidade::Paciente:
            sql = "SELECT id FROM Paciente WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.cpf) { sql += " AND cpf=?"; parametros.push_back(*filtros.cpf); }
            if (filtros.nome) { sql += " AND nome=?"; parametros.push_back(*filtros.nome); }
            if (filtros.login) { sql += " AND login=?"; parametros.push_back(*filtros.login); }
            if (filtros.ativo) { sql += " AND ativo=?"; parametros.push_back(*filtros.ativo); }
            if (filtros.prioridade) { sql += " AND prioridade=?"; parametros.push_back(*filtros.prioridade); }
            break;
        case Entidade::Acompanhante:
            sql = "SELECT id FROM Acompanhante WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.cpf) { sql += " AND cpf=?"; parametros.push_back(*filtros.cpf); }
            if (filtros.pacienteId) { sql += " AND paciente_id=?"; parametros.push_back(*filtros.pacienteId); }
            break;
        case Entidade::Atendente:
            sql = "SELECT id FROM Atendente WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.cpf) { sql += " AND cpf=?"; parametros.push_back(*filtros.cpf); }
            if (filtros.login) { sql += " AND login=?"; parametros.push_back(*filtros.login); }
            if (filtros.ativo) { sql += " AND ativo=?"; parametros.push_back(*filtros.ativo); }
            break;
        case Entidade::Administrador:
            sql = "SELECT id FROM Administrador WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.cpf) { sql += " AND cpf=?"; parametros.push_back(*filtros.cpf); }
            if (filtros.login) { sql += " AND login=?"; parametros.push_back(*filtros.login); }
            if (filtros.ativo) { sql += " AND ativo=?"; parametros.push_back(*filtros.ativo); }
            break;
        case Entidade::ProfissionalSaude:
            sql = "SELECT id FROM ProfissionalSaude WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.cpf) { sql += " AND cpf=?"; parametros.push_back(*filtros.cpf); }
            if (filtros.login) { sql += " AND login=?"; parametros.push_back(*filtros.login); }
            if (filtros.registro) { sql += " AND registroProfissional=?"; parametros.push_back(*filtros.registro); }
            if (filtros.especialidadeId) { sql += " AND especialidade_id=?"; parametros.push_back(*filtros.especialidadeId); }
            break;
        case Entidade::Medico:
            sql = "SELECT id FROM Medico WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            break;
        case Entidade::Enfermeiro:
            sql = "SELECT id FROM Enfermeiro WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            break;
        case Entidade::Especialidade:
            sql = "SELECT id FROM Especialidade WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.nome) { sql += " AND nome=?"; parametros.push_back(*filtros.nome); }
            break;
        case Entidade::Hospital:
            sql = "SELECT id FROM Hospital WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            break;
        case Entidade::Setor:
            sql = "SELECT id FROM Setor WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.hospitalId) { sql += " AND hospital_id=?"; parametros.push_back(*filtros.hospitalId); }
            break;
        case Entidade::SetorEspecialidade:
            sql = "SELECT setor_id FROM SetorEspecialidade WHERE 1=1";
            if (filtros.setorId) { sql += " AND setor_id=?"; parametros.push_back(*filtros.setorId); }
            if (filtros.especialidadeId) { sql += " AND especialidade_id=?"; parametros.push_back(*filtros.especialidadeId); }
            break;
        case Entidade::Leito:
            sql = "SELECT id FROM Leito WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.status) { sql += " AND status=?"; parametros.push_back(*filtros.status); }
            if (filtros.setorId) { sql += " AND setor_id=?"; parametros.push_back(*filtros.setorId); }
            if (filtros.pacienteId) { sql += " AND paciente_id=?"; parametros.push_back(*filtros.pacienteId); }
            break;
        case Entidade::Atendimento:
            sql = "SELECT id FROM Atendimento WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.status) { sql += " AND status=?"; parametros.push_back(*filtros.status); }
            if (filtros.prioridade) { sql += " AND prioridade=?"; parametros.push_back(*filtros.prioridade); }
            if (filtros.pacienteId) { sql += " AND paciente_id=?"; parametros.push_back(*filtros.pacienteId); }
            if (filtros.data) { sql += " AND data=?"; parametros.push_back(*filtros.data); }
            break;
        case Entidade::AtendimentoProfissional:
            sql = "SELECT profissional_id FROM AtendimentoProfissional WHERE 1=1";
            if (filtros.atendimentoId) { sql += " AND atendimento_id=?"; parametros.push_back(*filtros.atendimentoId); }
            if (filtros.profissionalId) { sql += " AND profissional_id=?"; parametros.push_back(*filtros.profissionalId); }
            break;
        case Entidade::Procedimento:
            sql = "SELECT id FROM Procedimento WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.atendimentoId) { sql += " AND atendimento_id=?"; parametros.push_back(*filtros.atendimentoId); }
            if (filtros.executado) { sql += " AND executado=?"; parametros.push_back(*filtros.executado); }
            break;
        case Entidade::RecursoHospitalar:
            sql = "SELECT id FROM RecursoHospitalar WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.nome) { sql += " AND nome=?"; parametros.push_back(*filtros.nome); }
            break;
        case Entidade::Equipamento:
            sql = "SELECT id FROM Equipamento WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.status) { sql += " AND status=?"; parametros.push_back(*filtros.status); }
            break;
        case Entidade::Material:
            sql = "SELECT id FROM Material WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            break;
        case Entidade::SetorRecurso:
            sql = "SELECT recurso_id FROM SetorRecurso WHERE 1=1";
            if (filtros.setorId) { sql += " AND setor_id=?"; parametros.push_back(*filtros.setorId); }
            if (filtros.recursoId) { sql += " AND recurso_id=?"; parametros.push_back(*filtros.recursoId); }
            break;
        case Entidade::Medicamento:
            sql = "SELECT id FROM Medicamento WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.nome) { sql += " AND nome=?"; parametros.push_back(*filtros.nome); }
            break;
        case Entidade::ReceitaMedica:
            sql = "SELECT id FROM ReceitaMedica WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.pacienteId) { sql += " AND paciente_id=?"; parametros.push_back(*filtros.pacienteId); }
            if (filtros.medicoId) { sql += " AND medico_id=?"; parametros.push_back(*filtros.medicoId); }
            if (filtros.emitida) { sql += " AND emitida=?"; parametros.push_back(*filtros.emitida); }
            break;
        case Entidade::ItemReceita:
            sql = "SELECT id FROM ItemReceita WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.receitaId) { sql += " AND receita_id=?"; parametros.push_back(*filtros.receitaId); }
            if (filtros.medicamentoId) { sql += " AND medicamento_id=?"; parametros.push_back(*filtros.medicamentoId); }
            break;
        case Entidade::FilaAtendimento:
            sql = "SELECT id FROM FilaAtendimento WHERE 1=1";
            if (filtros.id) { sql += " AND id=?"; parametros.push_back(*filtros.id); }
            if (filtros.setorId) { sql += " AND setor_id=?"; parametros.push_back(*filtros.setorId); }
            break;
        case Entidade::ItemFila:
            sql = "SELECT atendimento_id FROM ItemFila WHERE 1=1";
            if (filtros.filaId) { sql += " AND fila_id=?"; parametros.push_back(*filtros.filaId); }
            if (filtros.atendimentoId) { sql += " AND atendimento_id=?"; parametros.push_back(*filtros.atendimentoId); }
            sql += " ORDER BY posicao ASC";
            break;
    }

    return buscarIds(sql, parametros);
}

bool Repositorio::verificarRelacionamento(Entidade entidade,
                                          int primeiroId,
                                          int segundoId) {
    switch (entidade) {
        case Entidade::SetorEspecialidade:
            return existe("SELECT 1 FROM SetorEspecialidade WHERE setor_id=? AND especialidade_id=?",
                          {primeiroId, segundoId});
        case Entidade::AtendimentoProfissional:
            return existe("SELECT 1 FROM AtendimentoProfissional WHERE atendimento_id=? AND profissional_id=?",
                          {primeiroId, segundoId});
        case Entidade::SetorRecurso:
            return existe("SELECT 1 FROM SetorRecurso WHERE setor_id=? AND recurso_id=?",
                          {primeiroId, segundoId});
        default:
            return false;
    }
}