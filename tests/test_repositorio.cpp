
#include "Repositorio.h"

#include <iostream>
#include <vector>
#include <string>
#include <ctime>

using namespace std;

int testarRepositorio() {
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
        20,
        hospitalId
    );

    cout << "Setor: " << setorId << endl;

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
        "(31) 98888-7777",
        "maria@email.com",
        "maria" + identificador,
        "senha_hash",
        true,
        "Manha",
        "CRM-" + identificador,
        especialidadeId
    );

    cout << "Medico: " << medicoId << endl;

    // 8. Enfermeiro completo
    cout << "\n--- Enfermeiro ---\n";

    int enfermeiroId = repo.cadastrarEnfermeiroCompleto(
        "Carlos Souza",
        "ENF" + identificador,
        "1990-07-10",
        "(31) 97777-6666",
        "carlos@email.com",
        "carlos" + identificador,
        "senha_hash",
        true,
        "Tarde",
        "COREN-" + identificador,
        especialidadeId
    );

    cout << "Enfermeiro: " << enfermeiroId << endl;

    // 9. Acompanhante
    cout << "\n--- Acompanhante ---\n";

    int acompanhanteId = repo.cadastrarAcompanhante(
        "Ana Silva",
        "ACP" + identificador,
        "2002-01-10",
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
        pacienteId
    );

    cout << "Atendimento: " << atendimentoId << endl;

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
        atendimentoId
    );

    cout << "Procedimento: " << procedimentoId << endl;

    // 14. Receita medica
    cout << "\n--- Receita medica ---\n";

    int receitaId = repo.cadastrarReceitaMedica(
        "2026-11-28",
        "Receita de teste",
        true,
        pacienteId,
        medicoId
    );

    cout << "Receita: " << receitaId << endl;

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

    cout << "\n===== FIM DOS TESTES =====\n";

    return 0;
}

int main() {
    return testarRepositorio();
}
