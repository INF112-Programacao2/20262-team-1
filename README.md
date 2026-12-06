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

bash
sudo apt update
sudo apt install g++ make libsqlite3-dev sqlite3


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