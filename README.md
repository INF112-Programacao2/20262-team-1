<div align="center">

#  Sistema de Gestão de Atendimento e Fluxo Hospitalar

Sistema desenvolvido em C++ para gerenciamento do atendimento e do fluxo hospitalar, com foco na organização de pacientes, profissionais, setores e atendimentos.

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![SQLite](https://img.shields.io/badge/SQLite-3-003B57?logo=sqlite&logoColor=white)
![Make](https://img.shields.io/badge/build-Makefile-6D00CC)
![UFV](https://img.shields.io/badge/UFV-INF%20112-2E7D32)

</div>

---

##  Índice

- [Funcionalidades](#-funcionalidades)
- [Tecnologias utilizadas](#-tecnologias-utilizadas)
- [Pré-requisitos](#-pré-requisitos)
- [Compilar e executar](#-compilar-e-executar)
- [Estrutura de pastas](#-estrutura-de-pastas)
- [Módulos](#-módulos)
- [Hierarquia de usuários](#-hierarquia-de-usuários)
- [Divisão do trabalho](#-divisão-do-trabalho)
- [Documentação](#-documentação)

---

##  Funcionalidades

###  Modo Interativo

- Cadastro e gerenciamento de pacientes e usuários;
- Gerenciamento do fluxo de consultas e atendimentos;
- Gerenciamento de setores, quartos e leitos;
- Acompanhamento da fila de atendimento e consultas.

###  Modo Headless

- Processamento em lote de novos pacientes a partir de arquivo `.csv` via linha de comando (`--lote`), sem interface gráfica;
- Simulação automática de chamadas nas filas (`--chamar`) e exportação de relatórios operacionais e de auditoria em `.txt`.

---

##  Tecnologias utilizadas

| Tecnologia | Uso |
|---|---|
| **C++17** | Linguagem de programação |
| **SQLite** | Armazenamento e gerenciamento dos dados |
| **Makefile** | Automação da compilação do projeto |

---

##  Pré-requisitos

Para compilar e executar o projeto, é necessário ter instalado:

- Compilador C++ com suporte a C++17;
- GNU Make;
- SQLite3 e sua biblioteca de desenvolvimento.

Em distribuições Ubuntu/Debian, as dependências podem ser instaladas com:

```bash
sudo apt update
sudo apt install g++ make libsqlite3-dev sqlite3
```

---

##  Compilar e executar

```bash
make                       # compila e gera bin/programa
make run                   # compila e executa o programa
make test-test_usuarios    # compila e roda um teste (troque pelo nome do arquivo em tests/)
make clean                 # apaga as pastas build/ e bin/
```
### Executando o Modo Headless (processamento em lote)

Para rodar o sistema sem interface web, passe um arquivo CSV de entrada com `--lote`:

```bash
./bin/programa --lote tests/lote_exemplo.csv --chamar 2
```
> [!TIP]
> Depois de baixar uma versão que moveu arquivos de pasta, rode `make clean` antes do `make`.


---

##  Estrutura de pastas

```text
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
```

---

##  Módulos

O projeto está organizado em cinco módulos. Cada um tem a sua pasta em `include/<modulo>/` e `src/<modulo>/`.

| Módulo | Conteúdo |
|---|---|
|  `usuarios` | Usuario, Acompanhante, Funcionario, ProfissionalSaude, Atendente, Administrador, ControleAcesso, CadastroUsuarios, AcessoNegadoException |
|  `atendimento` | Paciente, Atendimento, Procedimento, ReceitaMedica, ItemReceita, Medicamento e enums |
|  `hospital` | Hospital, Setor, Leito, Especialidade, RecursoHospitalar, Equipamento, Material e enums |
|  `fluxo` | FilaAtendimento, GerenciadorFluxo, ServicoNotificacao, SimuladorHospitalar, ProcessadorLote, Relatorio, RegistroAuditoria |
|  `banco` | Repositorio (persistência em SQLite) |

---
## Diagrama de classes
[diagrama_de_classes_1.pdf](https://github.com/user-attachments/files/36127200/diagrama_de_classes_1.pdf)

---

##  Hierarquia de usuários

`Usuario` é a superclasse abstrata (`visualizarDados()` é virtual puro), e cada tipo de usuário especializa o seu comportamento.

```mermaid
classDiagram
    Usuario <|-- Acompanhante
    Usuario <|-- Funcionario
    Funcionario <|-- ProfissionalSaude
    Funcionario <|-- Atendente
    Funcionario <|-- Administrador
    class Usuario {
        <<abstract>>
    }
```

---

##  Divisão do trabalho

Cada integrante ficou responsável por uma parte do projeto:

| | Integrante | GitHub | Responsabilidade |
|---|---|---|---|
| <img src="https://github.com/sckypper.png" width="40"> | **Maria Luísa** | [@sckypper](https://github.com/sckypper) | Organização geral do projeto e separação em módulos (PR #15), incluindo os ajustes no Makefile e na documentação. Também desenvolveu o módulo `usuarios`: hierarquia de usuários com herança e polimorfismo, validação com exceções, `ControleAcesso` com a `AcessoNegadoException`, `CadastroUsuarios` e a ligação do controle de acesso ao simulador. |
| <img src="https://github.com/Rafael-mod.png" width="40"> | **Rafael Modesto** | [@Rafael-mod](https://github.com/Rafael-mod) | Módulo `fluxo`: fila de atendimento por prioridade (`FilaAtendimento`), regras de encaminhamento por gravidade, complexidade do setor e pediatria (`GerenciadorFluxo`), notificações e alertas (`ServicoNotificacao`), geração de relatórios de ocupação (`Relatorio`) e o `SimuladorHospitalar`, com cenários de sobrecarga, interdição de setores e comparação entre cenários. |
| <img src="https://github.com/claraoliveira14.png" width="40"> | **Clara Oliveira** | [@claraoliveira14](https://github.com/claraoliveira14) | Módulo `atendimento`: o `Paciente` e seu histórico, o `Atendimento` com seus status e procedimentos, e as receitas médicas (`ReceitaMedica`, `ItemReceita` e `Medicamento`). Também fez a ligação do paciente com o acompanhante. |
| <img src="https://github.com/AninhaBea.png" width="40"> | **Ana Moura** | [@AninhaBea](https://github.com/AninhaBea) | Módulos `hospital` e `banco`: estrutura do hospital (setores, leitos, especialidades, recursos, equipamentos e materiais) e persistência dos dados em SQLite com o `Repositorio`. Também desenvolveu o `ProcessadorLote`, que importa pacientes em lote para o modo headless. |

---

##  Documentação

- [`CONTRATO.md`](CONTRATO.md): acordos de organização, programação e colaboração do grupo.
- [`backend/API_CONTRACT.md`](backend/API_CONTRACT.md): endpoints e formatos JSON da API.
- [`backend/GUIA_BACKEND.md`](backend/GUIA_BACKEND.md): guia de preparação do backend.
