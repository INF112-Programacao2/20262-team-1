<div align="center">

#  Sistema de Gestão de Atendimento e Fluxo Hospitalar

Sistema desenvolvido em C++ para gerenciamento do atendimento e do fluxo hospitalar, com foco na organização de pacientes, profissionais, setores e atendimentos.

![C++17](https://img.shields.io/badge/C%2B%2B-17-00599C?logo=cplusplus&logoColor=white)
![SQLite](https://img.shields.io/badge/SQLite-3-003B57?logo=sqlite&logoColor=white)
![Make](https://img.shields.io/badge/build-Makefile-6D00CC)
![UFV](https://img.shields.io/badge/UFV-INF%20112-2E7D32)

</div>

---

<a id="indice"></a>
##  Índice

1. [Sobre o projeto](#sobre)
2. [Funcionalidades](#funcionalidades)
3. [Como o sistema funciona](#funcionamento)
4. [Tecnologias utilizadas](#tecnologias)
5. [Pré-requisitos](#pre-requisitos)
6. [Compilar e executar](#executar)
7. [Estrutura de pastas](#pastas)
8. [Módulos](#modulos)
9. [Hierarquia de usuários](#usuarios)
10. [Diagrama de classes](#diagrama)
11. [Testes](#testes)
12. [Divisão do trabalho](#divisao)
13. [Documentação](#documentacao)

---

<a id="sobre"></a>
##  Sobre o projeto

Quando alguém chega a um hospital, duas perguntas decidem muita coisa: **quem precisa ser atendido primeiro** e **para onde essa pessoa deve ir**. Este projeto é a nossa resposta a elas, escrita em C++.

Este é o trabalho prático final da disciplina **INF 112 – Programação II (UFV)**. Desenvolvemos um sistema que simula a rotina de um hospital, da chegada do paciente até o fim do atendimento: ele é cadastrado, recebe uma **prioridade de atendimento**, entra na **fila do setor** mais adequado, é chamado, atendido por um profissional de saúde e, no fim, o atendimento é finalizado e a receita médica é liberada.

Mais do que guardar cadastros, o sistema **organiza o fluxo**. Ele ordena as filas pela gravidade de cada caso, sugere o setor considerando a lotação, a complexidade e o atendimento pediátrico, avisa sobre chamadas, mudanças de setor e sobrecargas, e registra cada ação na auditoria. Na prática, isso significa que os casos mais graves são atendidos primeiro, os setores têm a lotação acompanhada e cada pessoa enxerga apenas o que tem permissão para ver.

Além do atendimento em si, o sistema cuida da **estrutura do hospital** (setores, leitos, equipamentos e materiais), gera **relatórios** e permite **simular cenários**, como um surto de pacientes ou a interdição de um setor, para comparar como o hospital reagiria. Pacientes e acompanhantes autorizados também podem acompanhar o andamento do atendimento.

Por trás da interface, o projeto reúne o que estudamos na disciplina: herança e polimorfismo, tratamento de exceções, organização em módulos, persistência em SQLite e até um servidor HTTP próprio, escrito em C++ sem bibliotecas externas.

<p align="center">
  <img src="docs/img/interface-entrada.png" alt="Tela de entrada da interface web do sistema, com a escolha do perfil e a escala de classificação de risco" width="800">
  <br>
  <sub>Tela de entrada da interface web: a pessoa escolhe o perfil e entra. À esquerda, a escala de classificação de risco usada nas filas.</sub>
</p>

**Objetivo:** apoiar a organização do atendimento e do fluxo de pessoas em um hospital, reunindo em um só sistema:

- a **ordem de atendimento**, definida pela classificação de risco de cada paciente;
- a **distribuição entre os setores**, com sugestão de encaminhamento e alertas de sobrecarga;
- o **controle da estrutura do hospital**: setores, leitos, equipamentos e materiais;
- o **acompanhamento do atendimento** pelo paciente e pelo acompanhante autorizado;
- o **controle de acesso** por perfil e o **registro das ações** em auditoria;
- o **apoio à tomada de decisão**, com relatórios e simulação de cenários.

**Para quem serve:** o sistema tem perfis diferentes de uso, cada um com as suas permissões:

| Perfil | Papel no sistema |
|---|---|
| **Administrador** | Gerencia a estrutura do hospital (setores, leitos, recursos), cadastra usuários e acompanha relatórios, auditoria e simulações |
| **Atendente (recepção)** | Cadastra pacientes, abre atendimentos e gerencia as filas |
| **Profissional de saúde** | Realiza e finaliza atendimentos, executa procedimentos e emite receitas |
| **Paciente** | Acompanha o próprio atendimento |
| **Acompanhante** | Acompanha o atendimento do paciente ao qual está vinculado, se tiver autorização |

O projeto funciona de duas formas: uma **interface web** (modo interativo) e um **processamento em lote sem interface** (modo headless). Veja as duas na seção [Funcionalidades](#funcionalidades).

---

<a id="funcionalidades"></a>
##  Funcionalidades

###  Modo Interativo

Interface web com uma tela de entrada por perfil e um menu próprio para cada um:

- Cadastro e gerenciamento de pacientes e usuários;
- Gerenciamento do fluxo de consultas e atendimentos;
- Gerenciamento de setores, quartos e leitos;
- Acompanhamento da fila de atendimento e consultas;
- Recursos do hospital (equipamentos e materiais), equipe, receitas e notificações;
- Relatórios, auditoria das ações e configuração dos limites do fluxo (perfil administrador);
- Simulação de cenários, com lote de pacientes, sobrecarga de setores e comparação de cenários (perfil administrador);
- Área "Meu atendimento" para o paciente e para o acompanhante.

###  Modo Headless

- Processamento em lote de novos pacientes a partir de arquivo `.csv` via linha de comando (`--lote`), sem interface gráfica;
- Simulação automática de chamadas nas filas (`--chamar`) e exportação de relatórios operacionais e de auditoria em `.txt`.

---

<a id="funcionamento"></a>
##  Como o sistema funciona

### Caminho de um paciente

1. **Cadastro:** a recepção cadastra o paciente. O CPF não pode se repetir e os dados são validados.
2. **Abertura do atendimento:** a recepção abre o atendimento com uma prioridade de **1 (não urgente)** a **5 (emergência)**. Se nenhum setor for escolhido, o `GerenciadorFluxo` recomenda um, considerando a lotação, o nível de complexidade do setor e o atendimento pediátrico.
3. **Fila:** o paciente entra na fila do setor (`FilaAtendimento`). A ordem segue a prioridade e, no empate, a ordem de chegada. O paciente é avisado pelo `ServicoNotificacao`.
4. **Chamada e atendimento:** o próximo da fila é chamado e um profissional de saúde assume o atendimento, adiciona e executa procedimentos.
5. **Finalização:** o atendimento só termina se não houver procedimentos pendentes. A receita médica só fica visível para o paciente depois disso.
6. **Acompanhamento:** o paciente (e o acompanhante autorizado) consulta o status e a posição na fila.

Durante todo o caminho, o sistema emite **notificações** (chamadas, mudanças de setor e alertas de sobrecarga) e registra as ações na **auditoria**.

### Arquitetura em camadas

```mermaid
flowchart TD
    A["Navegador<br/>(pasta web/)"] -->|"requisições HTTP / JSON"| B["ServidorHttp + ApiHospital<br/>(módulo web)"]
    B --> C["SistemaHospitalar<br/>(fachada)"]
    H["Modo headless<br/>(--lote arquivo.csv)"] --> C
    C --> D["usuarios<br/>(quem pode o quê)"]
    C --> E["atendimento<br/>(paciente e atendimento)"]
    C --> F["hospital<br/>(setores, leitos, recursos)"]
    C --> G["fluxo<br/>(fila, regras, simulação, relatórios)"]
    C --> I["banco<br/>(SQLite)"]
```

- A `SistemaHospitalar` é a **fachada**: reúne as classes do domínio, é dona dos objetos (pacientes, funcionários, atendimentos, filas...) e é o único ponto de entrada usado pela interface web e pelo modo em lote. Assim, as mesmas regras valem nos dois modos.
- Toda operação que altera dados recebe o usuário que a executa. As permissões são conferidas (`ControleAcesso`) e a ação é registrada na auditoria (`RegistroAuditoria`).
- A `ApiHospital` transforma as exceções da fachada em respostas HTTP: dado inválido vira **400**, sem permissão vira **403** e não encontrado vira **404**.
- Os dados ficam em um banco SQLite (`dados/hospital.db`), gravado e carregado pelo `Repositorio`. Na primeira execução o banco é criado com dados de exemplo.
- A entrada na interface é **sem senha**, por ser um protótipo acadêmico: a pessoa escolhe qual perfil usar.

### Tratamento de erros

Dados inválidos (nome ou CPF vazios, idade negativa, CPF repetido, ponteiro nulo) lançam `std::invalid_argument`. Tentativas sem permissão lançam a exceção própria `AcessoNegadoException`, que herda de `std::runtime_error`. Resultados normais, como "não encontrado", são devolvidos como `nullptr` ou `false`.

---

<a id="tecnologias"></a>
##  Tecnologias utilizadas

| Tecnologia | Uso |
|---|---|
| **C++17** | Linguagem de programação |
| **SQLite** | Armazenamento e gerenciamento dos dados |
| **Makefile** | Automação da compilação do projeto |
| **HTML, CSS e JavaScript** | Interface web (pasta `web/`) |

O servidor HTTP é escrito em C++ e **não usa bibliotecas externas**: funciona com os sockets do sistema, no Linux (POSIX) e no Windows (Winsock).

---

<a id="pre-requisitos"></a>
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

<a id="executar"></a>
##  Compilar e executar

```bash
make                       # compila e gera bin/programa
make run                   # compila e executa o programa
make test-test_usuarios    # compila e roda um teste (troque pelo nome do arquivo em tests/)
make clean                 # apaga as pastas build/ e bin/
```

> [!TIP]
> Depois de baixar uma versão que moveu arquivos de pasta, rode `make clean` antes do `make`.

> [!IMPORTANT]
> Execute sempre a partir da **raiz do projeto**: o programa procura a pasta `web/` e grava o banco em `dados/`.

###  Modo interativo (interface web)

```bash
make run
```

Depois, abra **http://localhost:8080** no navegador e escolha um perfil para entrar. Opções:

| Opção | O que faz |
|---|---|
| `--porta N` | Usa outra porta (padrão: 8080) |
| `--rede` | Permite o acesso de outros computadores da rede |
| `--banco ARQUIVO.db` | Usa outro arquivo de banco (padrão: `dados/hospital.db`) |
| `--sem-banco` | Não grava nada: os dados ficam só na memória |
| `--ajuda` | Mostra as opções |

Exemplo: `./bin/programa --porta 9000 --sem-banco`

###  Modo headless (processamento em lote)

Para rodar o sistema sem interface web, passe um arquivo CSV de entrada com `--lote`:

```bash
./bin/programa --lote tests/lote_exemplo.csv --chamar 2
```

| Opção | O que faz |
|---|---|
| `--lote ARQUIVO.csv` | Processa o lote e gera os relatórios |
| `--chamar N` | Chama os N primeiros de cada fila depois da carga (só funciona junto com `--lote`) |
| `--saida PASTA` | Pasta dos relatórios (padrão: `relatorios`) |

O CSV é separado por `;` e tem o formato abaixo (veja `tests/lote_exemplo.csv`):

```text
idPaciente;nome;cpf;idade;prioridade;tempoEstimadoMin;idAtendimento;data
```

Como funciona:

- O arquivo é lido e validado pelo `ProcessadorLote`. Se tiver erro de formato, nada é processado, e uma prioridade fora da faixa de 1 a 5 é ajustada para o limite mais próximo.
- Cada paciente é cadastrado e tem o atendimento aberto pela fachada, e o setor é escolhido pelo `GerenciadorFluxo`. Uma linha com problema (um CPF repetido, por exemplo) é recusada sem impedir as outras.
- São gerados quatro arquivos na pasta de saída: `resumo_lote.txt`, `relatorio_filas.txt`, `relatorio_ocupacao.txt` e `auditoria.txt`.
- O código de saída permite usar o modo em scripts: **0** (tudo certo), **1** (erro) e **2** (lote processado com linhas recusadas).

---

<a id="pastas"></a>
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
  web/              SistemaHospitalar, ApiHospital, ServidorHttp, Json
src/                implementacoes (.cpp), mesmas subpastas, mais o main.cpp
tests/              testes (test_*.cpp) e o lote de exemplo (lote_exemplo.csv)
web/                interface web (index.html, css/ e js/)
dados/              banco SQLite usado pela interface (hospital.db)
CONTRATO.md         acordos de desenvolvimento do grupo
Makefile            compilacao, execucao e testes
```

---

<a id="modulos"></a>
##  Módulos

O projeto está organizado em módulos. Cada um tem a sua pasta em `include/<modulo>/` (cabeçalhos) e `src/<modulo>/` (implementações).

| Módulo | Pastas | Principais classes | Responsabilidade |
|---|---|---|---|
|  `usuarios` | `include/usuarios/` e `src/usuarios/` | Usuario, Acompanhante, Funcionario, ProfissionalSaude, Atendente, Administrador, ControleAcesso, CadastroUsuarios, AcessoNegadoException | Os tipos de usuário, suas permissões e o cadastro sem CPF repetido |
|  `atendimento` | `include/atendimento/` e `src/atendimento/` | Paciente, Atendimento, Procedimento, ReceitaMedica, ItemReceita, Medicamento e os enums Prioridade e StatusAtendimento | O paciente, o atendimento com seu status e procedimentos, e as receitas |
|  `hospital` | `include/hospital/` e `src/hospital/` | Hospital, Setor, Leito, Especialidade, RecursoHospitalar, Equipamento, Material e os enums StatusLeito e StatusEquipamento | A estrutura física do hospital: setores, leitos e recursos |
|  `fluxo` | `include/fluxo/` e `src/fluxo/` | FilaAtendimento, GerenciadorFluxo, ServicoNotificacao, SimuladorHospitalar, ProcessadorLote, Relatorio, RegistroAuditoria | Filas por prioridade, regras de encaminhamento, alertas, simulações, lote, relatórios e auditoria |
|  `banco` | `include/banco/` e `src/banco/` | Repositorio | Persistência dos dados em SQLite |
|  `web` | `include/web/` e `src/web/` | SistemaHospitalar, ApiHospital, ServidorHttp, Json | Fachada que reúne o domínio, rotas da API, servidor HTTP e conversão para JSON |

O `main.cpp` fica solto em `src/` e os testes ficam todos soltos em `tests/`.

> [!NOTE]
> Para criar uma classe nova, coloque o `.h` e o `.cpp` na subpasta do módulo dela. Os `#include` são escritos só com o nome do arquivo (`#include "Paciente.h"`), e o Makefile encontra todas as subpastas sozinho.

---

<a id="usuarios"></a>
##  Hierarquia de usuários

`Usuario` é a **superclasse abstrata**: guarda o que todo usuário tem em comum (id, nome, CPF e idade) e declara `visualizarDados()` como virtual puro, então cada tipo mostra seus dados do seu jeito. `Paciente` e `Acompanhante` herdam direto dela. `Funcionario` também herda dela e é a base de três tipos de funcionário.

```mermaid
classDiagram
    Usuario <|-- Paciente
    Usuario <|-- Acompanhante
    Usuario <|-- Funcionario
    Funcionario <|-- ProfissionalSaude
    Funcionario <|-- Atendente
    Funcionario <|-- Administrador
    class Usuario {
        <<abstract>>
        id, nome, CPF, idade
        visualizarDados()*
    }
    class Funcionario {
        <<abstract>>
        matricula, setor
        getCargo()*
    }
```

| Classe | Herda de | Módulo | Características e responsabilidades |
|---|---|---|---|
| `Usuario` | (superclasse abstrata) | `usuarios` | Id, nome, CPF e idade. O construtor e os setters validam os dados e lançam `std::invalid_argument` se forem inválidos. O destrutor é virtual |
| `Paciente` | `Usuario` | `atendimento` | Prioridade, histórico de atendimentos, receitas e acompanhante. Consulta o status do atendimento, atualiza a prioridade e mostra a equipe responsável |
| `Acompanhante` | `Usuario` | `usuarios` | Parentesco, paciente vinculado e autorização (começa desautorizado). Só um acompanhante autorizado consulta o status do paciente, senão é lançada a `AcessoNegadoException` |
| `Funcionario` | `Usuario` | `usuarios` | Também abstrata (`getCargo()` é virtual puro). Guarda matrícula e setor (o id e o nome do setor) |
| `ProfissionalSaude` | `Funcionario` | `usuarios` | Registro profissional (CRM ou COREN). Realiza atendimentos e os finaliza, mas só se fizer parte da equipe e não houver pendências |
| `Atendente` | `Funcionario` | `usuarios` | Recepção: encaminha o atendimento para a fila (registrando no histórico do paciente e notificando) e chama o próximo |
| `Administrador` | `Funcionario` | `usuarios` | Gerencia a estrutura do hospital: adiciona e remove setores |

### Classes de apoio do módulo `usuarios`

| Classe | Função |
|---|---|
| `ControleAcesso` | Diz o que cada tipo de usuário pode fazer (gerenciar setores, cadastrar usuário, gerenciar a fila, realizar e finalizar atendimento, ver o próprio atendimento). O método `exigirPermissao` lança `AcessoNegadoException` quando a permissão é negada |
| `AcessoNegadoException` | Exceção própria do projeto, herda de `std::runtime_error`. A mensagem é "Acesso negado: " seguida da ação tentada |
| `CadastroUsuarios` | Guarda os usuários, é dona deles e não deixa repetir o CPF. Pode exigir a permissão do `ControleAcesso` para cadastrar |

---

<a id="diagrama"></a>
##  Diagrama de classes

[diagrama_de_classes_1.pdf](https://github.com/user-attachments/files/36127200/diagrama_de_classes_1.pdf)

---

<a id="testes"></a>
##  Testes

Cada arquivo de `tests/` é um programa de teste independente. Rode um por vez com `make test-<nome_do_arquivo>`:

| Comando | O que verifica |
|---|---|
| `make test-test_usuarios` | Usuários, validações, controle de acesso, fila, acompanhante e cadastro |
| `make test-test_hospitalar` | Hospital, setores, leitos, especialidades e recursos |
| `make test-test_fluxo_simulador` | `GerenciadorFluxo`, relatório de ocupação e simulador de cenários |
| `make test-test_lote_notificacao` | Importação em lote, ordenação da fila e notificações |
| `make test-test_novidades` | Complexidade dos setores, regras de fluxo e pediatria, simulador e lote |
| `make test-test_repositorio` | Persistência em SQLite (`Repositorio`) |

> [!NOTE]
> O comando `make test` não é usado porque cada teste tem o seu próprio `main`.

---

<a id="divisao"></a>
##  Divisão do trabalho

Cada integrante ficou responsável por uma parte do projeto:

<table>
  <tr>
    <td align="center" width="190">
      <a href="https://github.com/sckypper"><img src="https://github.com/sckypper.png" width="130" alt="Maria Luísa"></a><br>
      <b>Maria Luísa</b><br>
      <a href="https://github.com/sckypper">@sckypper</a>
    </td>
    <td>Organização geral do projeto e separação em módulos (PR #15), incluindo os ajustes no Makefile e na documentação. Também desenvolveu o módulo <code>usuarios</code>: hierarquia de usuários com herança e polimorfismo, validação com exceções, <code>ControleAcesso</code> com a <code>AcessoNegadoException</code>, <code>CadastroUsuarios</code> e a ligação do controle de acesso ao simulador.</td>
  </tr>
  <tr>
    <td align="center" width="190">
      <a href="https://github.com/Rafael-mod"><img src="https://github.com/Rafael-mod.png" width="130" alt="Rafael Modesto"></a><br>
      <b>Rafael Modesto</b><br>
      <a href="https://github.com/Rafael-mod">@Rafael-mod</a>
    </td>
    <td>Módulo <code>fluxo</code>: fila de atendimento por prioridade (<code>FilaAtendimento</code>), regras de encaminhamento por gravidade, complexidade do setor e pediatria (<code>GerenciadorFluxo</code>), notificações e alertas (<code>ServicoNotificacao</code>), geração de relatórios de ocupação (<code>Relatorio</code>) e o <code>SimuladorHospitalar</code>, com cenários de sobrecarga, interdição de setores e comparação entre cenários.</td>
  </tr>
  <tr>
    <td align="center" width="190">
      <a href="https://github.com/claraoliveira14"><img src="https://github.com/claraoliveira14.png" width="130" alt="Clara Oliveira"></a><br>
      <b>Clara Oliveira</b><br>
      <a href="https://github.com/claraoliveira14">@claraoliveira14</a>
    </td>
    <td>Módulo <code>atendimento</code>: o <code>Paciente</code> e seu histórico, o <code>Atendimento</code> com seus status e procedimentos, e as receitas médicas (<code>ReceitaMedica</code>, <code>ItemReceita</code> e <code>Medicamento</code>). Também fez a ligação do paciente com o acompanhante.</td>
  </tr>
  <tr>
    <td align="center" width="190">
      <a href="https://github.com/AninhaBea"><img src="https://github.com/AninhaBea.png" width="130" alt="Ana Moura"></a><br>
      <b>Ana Moura</b><br>
      <a href="https://github.com/AninhaBea">@AninhaBea</a>
    </td>
    <td>Módulos <code>hospital</code> e <code>banco</code>: estrutura do hospital (setores, leitos, especialidades, recursos, equipamentos e materiais) e persistência dos dados em SQLite com o <code>Repositorio</code>. Também desenvolveu o <code>ProcessadorLote</code>, que importa pacientes em lote para o modo headless.</td>
  </tr>
</table>

---

<a id="documentacao"></a>
##  Documentação

- [`CONTRATO.md`](CONTRATO.md): acordos de organização, programação e colaboração do grupo.
- [Diagrama de classes](#diagrama): diagrama em PDF com as classes do projeto.
- O cabeçalho dos arquivos `include/web/` documenta as rotas, a fachada e o servidor HTTP.