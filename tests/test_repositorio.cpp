
#include "Repositorio.h"

#include <iostream>
#include <vector>
#include <string>
#include <ctime>
#include <cstdio>
#include <stdexcept>

using namespace std;

bool testarMigracaoAcompanhante() {
    const string caminho = "hospital_migracao_" + to_string(time(nullptr)) +
                           "_" + to_string(clock()) + ".db";
    sqlite3* banco = nullptr;
    if (sqlite3_open(caminho.c_str(), &banco) != SQLITE_OK) {
        if (banco != nullptr) sqlite3_close(banco);
        remove(caminho.c_str());
        return false;
    }

    const char* schemaAntigo = R"(
        CREATE TABLE Acompanhante (
            id INTEGER PRIMARY KEY,
            nome TEXT NOT NULL,
            cpf TEXT UNIQUE NOT NULL,
            dataNascimento TEXT,
            telefone TEXT,
            email TEXT,
            login TEXT,
            senhaHash TEXT,
            ativo INTEGER NOT NULL DEFAULT 1,
            parentesco TEXT,
            paciente_id INTEGER,
            autorizado INTEGER NOT NULL DEFAULT 0
        );
        INSERT INTO Acompanhante (nome, cpf) VALUES ('Legado', 'LEGADO');
    )";
    const int resultado = sqlite3_exec(banco, schemaAntigo, nullptr, nullptr, nullptr);
    sqlite3_close(banco);
    if (resultado != SQLITE_OK) {
        remove(caminho.c_str());
        return false;
    }

    bool migrado = false;
    try {
        Repositorio repo(caminho);
        const auto idadeAntiga = repo.consultar(
            "SELECT idade FROM Acompanhante WHERE cpf='LEGADO'");
        migrado = idadeAntiga && idadeAntiga->size() == 1 &&
                  idadeAntiga->front().size() == 1 &&
                  !idadeAntiga->front().front() &&
                  repo.atualizarAcompanhante(
                      1, "Legado", "LEGADO", "1990-01-01", 36, "", "", "",
                      "", true, "", std::nullopt, false);
        const auto idadeAtualizada = repo.consultar(
            "SELECT idade FROM Acompanhante WHERE cpf='LEGADO'");
        migrado = migrado && idadeAtualizada &&
                  idadeAtualizada->size() == 1 &&
                  idadeAtualizada->front().front() == optional<string>("36");
    } catch (const exception&) {
        migrado = false;
    }

    remove(caminho.c_str());
    return migrado;
}

int testarRepositorio() {
    bool lancouErroDeConexao = false;
    try {
        Repositorio repo("diretorio_inexistente_" + to_string(time(nullptr)) +
                         "/hospital.db");
    } catch (const runtime_error&) {
        lancouErroDeConexao = true;
    }
    if (!lancouErroDeConexao || !testarMigracaoAcompanhante()) return 1;

    Repositorio repo("hospital_teste.db");

    cout << "===== TESTE DO REPOSITORIO =====\n";

    // Identificador para evitar CPF duplicado entre execucoes
    string identificador = to_string(time(nullptr));

    // 1. Especialidade
    cout << "\n--- Especialidade ---\n";

    int especialidadeId = repo.cadastrarEspecialidade(
        "Cardiologia",
        "Especialidade de doencas do coracao"
    );

    cout << "Especialidade: " << especialidadeId << endl;

    // 2. Hospital
    cout << "\n--- Hospital ---\n";

    int hospitalId = repo.cadastrarHospital(
        "Hospital Universitario",
        "Vicosa - MG"
    );

    cout << "Hospital: " << hospitalId << endl;

    // 3. Setor
    cout << "\n--- Setor ---\n";

    int setorId = repo.cadastrarSetor(
        "Cardiologia",
        "Setor de atendimento cardiologico",
        NivelComplexidade::MEDIA,
        20,
        hospitalId
    );

    cout << "Setor: " << setorId << endl;
    if (setorId == -1) return 1;
    if (!repo.atualizarSetor(
            setorId, "Cardiologia", "Setor de atendimento cardiologico",
            NivelComplexidade::ALTA, 22, hospitalId)) {
        return 1;
    }

    // 4. Relacionamento entre setor e especialidade
    cout << "\n--- Setor e especialidade ---\n";

    bool setorEspecialidade = repo.cadastrarSetorEspecialidade(
        setorId,
        especialidadeId
    );

    cout << "Relacionamento: "
         << (setorEspecialidade ? "OK" : "ERRO") << endl;

    // 5. Paciente
    cout << "\n--- Paciente ---\n";

    int pacienteId = repo.cadastrarPaciente(
        "Joao da Silva",
        identificador,
        "2000-05-15",
        26,
        "(31) 99999-9999",
        "joao@email.com",
        "joao" + identificador,
        "senha_hash",
        true,
        2
    );

    cout << "Paciente: " << pacienteId << endl;

    // 6. Atualizacao de paciente
    cout << "\n--- Atualizacao de paciente ---\n";

    if (pacienteId != -1) {
        bool atualizado = repo.atualizarPaciente(
            pacienteId,
            "Joao Atualizado",
            identificador,
            "2000-05-15",
            26,
            "(31) 98888-8888",
            "joao@email.com",
            "joao" + identificador,
            "senha_hash",
            true,
            1
        );

        cout << (atualizado ? "Atualizado!" : "Erro!") << endl;
    }

    // 7. Medico completo
    cout << "\n--- Medico ---\n";

    int medicoId = repo.cadastrarMedicoCompleto(
        "Maria Oliveira",
        "MED" + identificador,
        "1985-03-20",
        41,
        "(31) 98888-7777",
        "maria@email.com",
        "maria" + identificador,
        "senha_hash",
        true,
        "Manha",
        "CRM-" + identificador,
        especialidadeId,
        setorId
    );

    cout << "Medico: " << medicoId << endl;
    if (medicoId == -1) return 1;

    // 8. Enfermeiro completo
    cout << "\n--- Enfermeiro ---\n";

    int enfermeiroId = repo.cadastrarEnfermeiroCompleto(
        "Carlos Souza",
        "ENF" + identificador,
        "1990-07-10",
        36,
        "(31) 97777-6666",
        "carlos@email.com",
        "carlos" + identificador,
        "senha_hash",
        true,
        "Tarde",
        "COREN-" + identificador,
        especialidadeId,
        setorId
    );

    cout << "Enfermeiro: " << enfermeiroId << endl;
    if (enfermeiroId == -1) return 1;
    if (!repo.atualizarProfissionalSaude(
            medicoId, "Maria Oliveira", "MED" + identificador,
            "1985-03-20", 41, "(31) 98888-7777", "maria@email.com",
            "maria" + identificador, "senha_hash", true, "Manha",
            "CRM-" + identificador, especialidadeId, setorId)) {
        return 1;
    }

    // 8. Atendente e administrador
    int atendenteId = repo.cadastrarAtendente(
        "Paula Santos", "ATD" + identificador, "1995-08-12", 31,
        "(31) 95555-4444", "paula@email.com", "paula" + identificador,
        "senha_hash", true, "Noite", setorId
    );
    int administradorId = repo.cadastrarAdministrador(
        "Pedro Lima", "ADM" + identificador, "1988-06-02", 38,
        "(31) 94444-3333", "pedro@email.com", "pedro" + identificador,
        "senha_hash", true, "Integral", std::nullopt
    );
    if (atendenteId == -1 || administradorId == -1) return 1;
    auto dadosMedico = repo.consultar(
        "SELECT idade,setor_id FROM ProfissionalSaude WHERE id=?",
        {medicoId}
    );
    if (!dadosMedico || dadosMedico->size() != 1 ||
        dadosMedico->at(0).size() != 2 ||
        dadosMedico->at(0).at(0) != std::optional<std::string>("41") ||
        dadosMedico->at(0).at(1) != std::optional<std::string>(
            std::to_string(setorId))) {
        return 1;
    }

    auto setorAdministrador = repo.consultar(
        "SELECT setor_id FROM Administrador WHERE id=?",
        {administradorId}
    );
    if (!setorAdministrador || setorAdministrador->size() != 1 ||
        setorAdministrador->at(0).at(0).has_value()) {
        return 1;
    }

    auto resultadoVazio = repo.consultar(
        "SELECT id FROM Paciente WHERE id=?",
        {-1}
    );
    if (!resultadoVazio || !resultadoVazio->empty()) return 1;

    auto setores = repo.consultar("SELECT id,complexidade FROM Setor");
    if (!setores || setores->empty()) return 1;

    if (!repo.atualizarAtendente(
            atendenteId, "Paula Santos", "ATD" + identificador,
            "1995-08-12", 31, "(31) 95555-4444", "paula@email.com",
            "paula" + identificador, "senha_hash", true, "Noite", setorId) ||
        !repo.atualizarAdministrador(
            administradorId, "Pedro Lima", "ADM" + identificador,
            "1988-06-02", 38, "(31) 94444-3333", "pedro@email.com",
            "pedro" + identificador, "senha_hash", true, "Integral",
            std::nullopt)) {
        return 1;
    }

    // 9. Acompanhante
    cout << "\n--- Acompanhante ---\n";

    int acompanhanteId = repo.cadastrarAcompanhante(
        "Ana Silva",
        "ACP" + identificador,
        "2002-01-10",
        24,
        "(31) 96666-5555",
        "ana@email.com",
        "ana" + identificador,
        "senha_hash",
        true,
        "Filha",
        pacienteId,
        true
    );

    cout << "Acompanhante: " << acompanhanteId << endl;
    auto idadeAcompanhante = repo.consultar(
        "SELECT idade FROM Acompanhante WHERE id=?", {acompanhanteId});
    if (!idadeAcompanhante || idadeAcompanhante->size() != 1 ||
        idadeAcompanhante->front().front() != optional<string>("24")) {
        return 1;
    }

    if (!repo.atualizarAcompanhante(
            acompanhanteId, "Ana Silva", "ACP" + identificador,
            "2002-01-10", 25, "(31) 96666-5555", "ana@email.com",
            "ana" + identificador, "senha_hash", true, "Filha", pacienteId,
            true)) {
        return 1;
    }
    idadeAcompanhante = repo.consultar(
        "SELECT idade FROM Acompanhante WHERE id=?", {acompanhanteId});
    if (!idadeAcompanhante || idadeAcompanhante->size() != 1 ||
        idadeAcompanhante->front().front() != optional<string>("25")) {
        return 1;
    }
    {
        Repositorio repoReaberto("hospital_teste.db");
        idadeAcompanhante = repoReaberto.consultar(
            "SELECT idade FROM Acompanhante WHERE id=?", {acompanhanteId});
        if (!idadeAcompanhante || idadeAcompanhante->size() != 1 ||
            idadeAcompanhante->front().front() != optional<string>("25")) {
            return 1;
        }
    }

    // 10. Leito
    cout << "\n--- Leito ---\n";

    int leitoId = repo.cadastrarLeito(
        "Ocupado",
        pacienteId,
        setorId
    );

    cout << "Leito: " << leitoId << endl;

    // 11. Atendimento
    cout << "\n--- Atendimento ---\n";

    int atendimentoId = repo.cadastrarAtendimento(
        "2026-11-28",
        "Em andamento",
        2,
        30.0,
        pacienteId,
        setorId
    );

    cout << "Atendimento: " << atendimentoId << endl;
    if (atendimentoId == -1) return 1;
    if (!repo.atualizarAtendimento(
            atendimentoId, "2026-11-28", "Em andamento", 2, 30.0,
            pacienteId, setorId)) {
        return 1;
    }

    // 12. Relacionar atendimento e profissional
    cout << "\n--- Atendimento e medico ---\n";

    bool atendimentoMedico = repo.cadastrarAtendimentoProfissional(
        atendimentoId,
        medicoId
    );

    cout << (atendimentoMedico ? "Vinculado!" : "Erro!") << endl;

    // 13. Procedimento
    cout << "\n--- Procedimento ---\n";

    int procedimentoId = repo.cadastrarProcedimento(
        "Eletrocardiograma",
        "Exame cardiologico",
        "Exame",
        20.0,
        "2026-11-28",
        false,
        atendimentoId,
        medicoId
    );

    cout << "Procedimento: " << procedimentoId << endl;
    if (procedimentoId == -1) return 1;
    if (!repo.atualizarProcedimento(
            procedimentoId, "Eletrocardiograma", "Exame cardiologico",
            "Exame", 20.0, "2026-11-28", false, atendimentoId, medicoId)) {
        return 1;
    }

    // 14. Receita medica
    cout << "\n--- Receita medica ---\n";

    int receitaId = repo.cadastrarReceitaMedica(
        "2026-11-28",
        "Receita de teste",
        true,
        pacienteId,
        medicoId,
        atendimentoId
    );

    cout << "Receita: " << receitaId << endl;
    if (receitaId == -1) return 1;
    if (!repo.atualizarReceitaMedica(
            receitaId, "2026-11-28", "Receita de teste", true,
            pacienteId, medicoId, atendimentoId)) {
        return 1;
    }

    // 15. Medicamento e item da receita
    cout << "\n--- Medicamento ---\n";

    int medicamentoId = repo.cadastrarMedicamento(
        "Medicamento de teste",
        "Descricao do medicamento"
    );

    cout << "Medicamento: " << medicamentoId << endl;

    if (receitaId != -1 && medicamentoId != -1) {
        int itemId = repo.cadastrarItemReceita(
            "1 comprimido",
            10,
            "Tomar conforme orientacao medica",
            receitaId,
            medicamentoId
        );

        cout << "Item da receita: " << itemId << endl;
    }

    // 16. Fila de atendimento
    cout << "\n--- Fila de atendimento ---\n";

    int filaId = repo.cadastrarFilaAtendimento(setorId);

    cout << "Fila: " << filaId << endl;

    if (filaId != -1 && atendimentoId != -1) {
        bool itemFila = repo.cadastrarItemFila(
            filaId,
            atendimentoId,
            1
        );

        cout << "Item na fila: "
             << (itemFila ? "OK" : "ERRO") << endl;
    }

    // 17. Recurso hospitalar e equipamento
    cout << "\n--- Recurso hospitalar ---\n";

    int recursoId = repo.cadastrarRecursoHospitalar(
        "Monitor cardiaco",
        "Monitor de acompanhamento"
    );

    cout << "Recurso: " << recursoId << endl;

    if (recursoId != -1) {
        bool equipamento = repo.cadastrarEquipamento(
            recursoId,
            "Disponivel"
        );

        cout << "Equipamento: "
             << (equipamento ? "OK" : "ERRO") << endl;

        bool vinculo = repo.cadastrarSetorRecurso(
            setorId,
            recursoId
        );

        cout << "Vinculo com setor: "
             << (vinculo ? "OK" : "ERRO") << endl;
    }

    // 18. Material
    cout << "\n--- Material ---\n";

    int materialRecursoId = repo.cadastrarRecursoHospitalar(
        "Luvas",
        "Luvas descartaveis"
    );

    if (materialRecursoId != -1) {
        bool material = repo.cadastrarMaterial(
            materialRecursoId,
            "Caixas",
            50.0
        );

        cout << "Material: "
             << (material ? "OK" : "ERRO") << endl;
    }

    // 19. Busca por ID
    cout << "\n--- Busca de paciente ---\n";

    FiltrosBusca filtros;
    filtros.id = pacienteId;

    vector<int> resultados = repo.buscar(
        Entidade::Paciente,
        filtros
    );

    cout << "Pacientes encontrados: " << resultados.size() << endl;

    for (int id : resultados) {
        cout << "ID encontrado: " << id << endl;
    }

    // 20. Busca por prioridade
    cout << "\n--- Busca por prioridade ---\n";

    FiltrosBusca filtroPrioridade;
    filtroPrioridade.prioridade = 1;

    vector<int> pacientesPrioritarios = repo.buscar(
        Entidade::Paciente,
        filtroPrioridade
    );

    cout << "Pacientes prioritarios: "
         << pacientesPrioritarios.size() << endl;

    // 21. Verificacao de relacionamento
    cout << "\n--- Verificacao de relacionamento ---\n";

    bool relacionamento = repo.verificarRelacionamento(
        Entidade::AtendimentoProfissional,
        atendimentoId,
        medicoId
    );

    cout << (relacionamento
        ? "Relacionamento encontrado!"
        : "Relacionamento nao encontrado!") << endl;

    const vector<string> tabelas = {
        "Paciente", "Acompanhante", "Atendente", "Administrador",
        "ProfissionalSaude", "Especialidade", "Medico", "Enfermeiro",
        "Hospital", "Setor", "SetorEspecialidade", "Leito", "Atendimento",
        "AtendimentoProfissional", "Procedimento", "RecursoHospitalar",
        "Equipamento", "Material", "SetorRecurso", "Medicamento",
        "ReceitaMedica", "ItemReceita", "FilaAtendimento", "ItemFila"
    };

    cout << "\n===== DADOS DE TODAS AS TABELAS =====\n";
    for (const string& tabela : tabelas) {
        auto definicoesColunas = repo.consultar(
            "PRAGMA table_info('" + tabela + "')"
        );
        if (!definicoesColunas) return 1;

        vector<string> colunas;
        for (const auto& definicao : *definicoesColunas) {
            if (definicao.size() < 2 || !definicao[1]) return 1;
            colunas.push_back(*definicao[1]);
        }

        auto linhas = repo.consultar("SELECT * FROM \"" + tabela + "\"");
        if (!linhas) return 1;

        cout << "\n-- " << tabela << " --\n";
        if (linhas->empty()) {
            cout << "(sem registros)\n";
            continue;
        }

        for (const auto& linha : *linhas) {
            for (size_t i = 0; i < linha.size(); ++i) {
                if (i > 0) cout << " | ";
                cout << colunas.at(i) << "=";
                cout << (linha[i] ? *linha[i] : "NULL");
            }
            cout << '\n';
        }
    }

    cout << "\n===== FIM DOS TESTES =====\n";

    return 0;
}

int main() {
    return testarRepositorio();
}
