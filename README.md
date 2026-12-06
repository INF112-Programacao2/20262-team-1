# Sistema de Gestão de Atendimento e Fluxo Hospitalar

Sistema desenvolvido em C++ para gerenciamento do atendimento e do fluxo hospitalar, com foco na organização de pacientes, profissionais, setores e atendimentos.

## Funcionalidades

### Modo Interativo
- Cadastro e gerenciamento de pacientes e usuários;
- Gerenciamento do fluxo de consultas e atendimentos;
- Gerenciamento de setores, quartos e leitos;
- Acompanhamento da fila de atendimento e consultas.

### Modo Headless
- Processamento em lote de novos pacientes;
- Geração de relatórios.

## Tecnologias utilizadas

- **C++17:** linguagem de programação;
- **SQLite:** armazenamento e gerenciamento dos dados;
- **Makefile:** automação da compilação do projeto.

## Pré-requisitos

Para compilar e executar o projeto, é necessário ter instalado:

- Compilador C++ com suporte a C++17;
- GNU Make;
- SQLite3 e sua biblioteca de desenvolvimento.

Em distribuições Ubuntu/Debian, as dependências podem ser instaladas com:

```bash
sudo apt update
sudo apt install g++ make libsqlite3-dev sqlite3
```

## Estrutura de pastas

~~~text
include/            cabecalhos (.h), uma subpasta por modulo
  usuarios/         Usuario, Funcionario, ProfissionalSaude, Atendente, Administrador,
                    Acompanhante, ControleAcesso, CadastroUsuarios, AcessoNegadoException
  atendimento/      Paciente, Atendimento, Procedimento, ReceitaMedica, ItemReceita,
                    Medicamento, Prioridade, StatusAtendimento
  hospital/         Hospital, Setor, Leito, Especialidade, RecursoHospitalar,
                    Equipamento, Material, StatusLeito, StatusEquipamento
  fluxo/            FilaAtendimento, GerenciadorFluxo, ServicoNotificacao,
                    SimuladorHospitalar, ProcessadorLote, Relatorio, RegistroAuditoria
  banco/            Repositorio
src/                implementacoes (.cpp), mesmas subpastas, mais o main.cpp
tests/              testes (test_*.cpp)
frontend/           interface web
backend/            documentacao da API
~~~

## Compilar e executar

~~~bash
make                       # compila e gera bin/programa
make run                   # compila e executa o programa
make test-test_usuarios    # compila e roda um teste (troque pelo nome do arquivo em tests/)
make clean                 # apaga as pastas build/ e bin/
~~~

Depois de baixar uma versao que moveu arquivos de pasta, rode `make clean` antes do `make`.

## Divisão do trabalho

O projeto está organizado em cinco módulos. Cada um tem a sua pasta em `include/<modulo>/` e `src/<modulo>/`, e cada integrante ficou responsável por uma parte.

| Módulo | Conteúdo |
|---|---|
| `usuarios` | Usuario, Acompanhante, Funcionario, ProfissionalSaude, Atendente, Administrador, ControleAcesso, CadastroUsuarios, AcessoNegadoException |
| `atendimento` | Paciente, Atendimento, Procedimento, ReceitaMedica, ItemReceita, Medicamento e enums |
| `hospital` | Hospital, Setor, Leito, Especialidade, RecursoHospitalar, Equipamento, Material e enums |
| `fluxo` | FilaAtendimento, GerenciadorFluxo, ServicoNotificacao, SimuladorHospitalar, ProcessadorLote, Relatorio, RegistroAuditoria |
| `banco` | Repositorio (persistência em SQLite) |

### Quem fez o quê

- **@sckypper (Maria Luísa):** organização geral do projeto e separação em módulos (PR #15), incluindo os ajustes no Makefile e na documentação. Também desenvolveu o módulo `usuarios`: hierarquia de usuários com herança e polimorfismo, validação com exceções, `ControleAcesso` com a `AcessoNegadoException`, `CadastroUsuarios` e a ligação do controle de acesso ao simulador.
- **@Rafael-mod (Rafael Modesto):** módulo `fluxo`: fila de atendimento por prioridade (`FilaAtendimento`), regras de encaminhamento por gravidade, complexidade do setor e pediatria (`GerenciadorFluxo`), notificações e alertas (`ServicoNotificacao`), geração de relatórios de ocupação (`Relatorio`) e o `SimuladorHospitalar`, com cenários de sobrecarga, interdição de setores e comparação entre cenários.
- **@claraoliveira14 (Clara Oliveira):** módulo `atendimento`: o `Paciente` e seu histórico, o `Atendimento` com seus status e procedimentos, e as receitas médicas (`ReceitaMedica`, `ItemReceita` e `Medicamento`). Também fez a ligação do paciente com o acompanhante.
- **@AninhaBea (Ana Moura):** módulos `hospital` e `banco`: estrutura do hospital (setores, leitos, especialidades, recursos, equipamentos e materiais) e persistência dos dados em SQLite com o `Repositorio`. Também desenvolveu o `ProcessadorLote`, que importa pacientes em lote para o modo headless.