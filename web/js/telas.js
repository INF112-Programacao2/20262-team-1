// Telas da aplicação. Cada tela busca os dados na API e devolve { titulo, subtitulo, acoes, conteudo }.

import { api } from "./api.js";
import {
  h, avisar, abrirDialogo, fecharDialogo, confirmar, formulario, campo, campoSelecao, campoTexto,
  RISCOS, tagRisco, escolhaRisco, etiquetaStatus, ESTADOS_LEITO, ESTADOS_EQUIPAMENTO,
  minutos, dataCurta, painel, vazio, executar, limpar, dialogoAberto,
} from "./ui.js";

export const estado = {
  usuario: null,
  hospital: null,
  rota: null,
  redesenhar: async () => {},
  filtroAtendimentos: "todos",
  buscaAtendimentos: "",
  buscaPacientes: "",
  relatorio: "ocupacao",
};

const ehAdmin = () => estado.usuario?.tipo === "administrador";
const ehAtendente = () => estado.usuario?.tipo === "atendente";
const ehProfissional = () => estado.usuario?.tipo === "profissional";

function botao(texto, onclick, variante = "", tipo = "button") {
  return h(`button.botao${variante}`, { type: tipo, onclick }, texto);
}

function botaoPequeno(texto, onclick, variante = ".botao--secundario") {
  return h(`button.botao.botao--pequeno${variante}`, { type: "button", onclick }, texto);
}

async function aposAcao() {
  await estado.redesenhar();
}

function saudacao() {
  const hora = new Date().getHours();
  if (hora < 12) return "Bom dia";
  if (hora < 18) return "Boa tarde";
  return "Boa noite";
}

function primeiroNome(nome) {
  return nome.split(" ")[0];
}

function ordinal(n) {
  return `${n}º`;
}

// ====================================================================== Diálogos compartilhados

/** Detalhe completo de um atendimento, com as ações que o perfil logado pode fazer */
export async function abrirAtendimento(id) {
  let atendimento;
  let receitas = [];
  try {
    atendimento = await api.get(`/atendimentos/${id}`);
    if (atendimento.paciente) {
      const paciente = await api.get(`/pacientes/${atendimento.paciente.id}`);
      receitas = paciente.receitas.filter((r) => r.atendimentoId === id);
    }
  } catch (e) {
    avisar(e.message, "erro");
    return;
  }

  const a = atendimento;
  const ativo = a.status === "EM_ESPERA" || a.status === "EM_ATENDIMENTO";
  const naEquipe = a.equipe.some((p) => p.id === estado.usuario.id);

  const recarregar = async () => { await aposAcao(); await abrirAtendimento(id); };
  const acao = (caminho, corpo, mensagem) => async () => {
    const r = await executar(() => api.post(`/atendimentos/${id}/${caminho}`, corpo), mensagem);
    if (r) await recarregar();
  };

  const acoes = [];
  if (ehAtendente() && a.status === "EM_ESPERA") {
    acoes.push(botao("Alterar classificação", () => dialogoPrioridade(a, recarregar), ".botao--secundario"));
    acoes.push(botao("Transferir de setor", () => dialogoTransferir(a, recarregar), ".botao--secundario"));
    acoes.push(botao("Registrar desistência", async () => {
      if (await confirmar("Registrar desistência", `${a.paciente.nome} sairá da fila de ${a.setor?.nome ?? "atendimento"}.`, "Registrar desistência", true)) {
        const r = await executar(() => api.post(`/atendimentos/${id}/cancelar`), "Desistência registrada.");
        if (r) await recarregar();
      } else {
        await abrirAtendimento(id);
      }
    }, ".botao--perigo"));
  }
  if (ehProfissional() && ativo) {
    if (a.status === "EM_ESPERA") {
      // O profissional pode tirar o paciente da fila e começar na hora
      acoes.push(botao("Iniciar atendimento", acao("assumir", {}, `Atendimento de ${a.paciente.nome} iniciado.`)));
    }
    if (a.status === "EM_ATENDIMENTO" && !naEquipe) {
      acoes.push(botao("Assumir atendimento", acao("assumir", {}, "Você entrou na equipe responsável.")));
    }
    acoes.push(botao("Solicitar procedimento", () => dialogoProcedimento(a, recarregar), ".botao--secundario"));
    if (a.status === "EM_ATENDIMENTO") {
      if (a.procedimentos.filter((p) => !p.executado).length > 1) {
        acoes.push(botao("Realizar todos os pendentes", acao("executar", {}, "Procedimentos realizados."), ".botao--secundario"));
      }
      if (estado.usuario.medico) {
        acoes.push(botao("Emitir receita", () => dialogoReceita(a, recarregar), ".botao--secundario"));
      }
    }
    acoes.push(botao("Alterar classificação", () => dialogoPrioridade(a, recarregar), ".botao--secundario"));
    acoes.push(botao("Transferir de setor", () => dialogoTransferir(a, recarregar), ".botao--secundario"));
    if (a.status === "EM_ATENDIMENTO") {
      acoes.push(botao("Finalizar atendimento", acao("finalizar", {}, "Atendimento finalizado."), a.pendencias ? ".botao--secundario" : ""));
    }
  }
  if (ehProfissional() && estado.usuario.medico && a.status === "FINALIZADO") {
    acoes.push(botao("Emitir receita", () => dialogoReceita(a, recarregar), ".botao--secundario"));
  }

  const situacao = a.status === "EM_ESPERA"
    ? `${ordinal(a.posicaoFila)} na fila, espera de ${minutos(a.esperaEstimadaMin)}`
    : a.status === "EM_ATENDIMENTO" ? "Sendo atendido agora" : "Encerrado";

  abrirDialogo(`Atendimento #${a.id}`, [
    h("dl.ficha-detalhe",
      h("div", h("dt", "Paciente"), h("dd", a.paciente ? `${a.paciente.nome}, ${a.paciente.idade} anos` : "—")),
      h("div", h("dt", "Classificação de risco"), h("dd", tagRisco(a.prioridade))),
      h("div", h("dt", "Setor"), h("dd", a.setor?.nome ?? "—")),
      h("div", h("dt", "Situação"), h("dd", etiquetaStatus(a.status))),
      h("div", h("dt", "Aberto em"), h("dd", dataCurta(a.data))),
      h("div", h("dt", "Andamento"), h("dd", situacao)),
      h("div", h("dt", "Tempo estimado"), h("dd", minutos(a.tempoEstimadoMin)))),

    h("section.secao-detalhe",
      h("h3", "Equipe responsável"),
      a.equipe.length === 0
        ? h("p.texto-suave", a.status === "EM_ESPERA" ? "A equipe é definida quando o paciente for chamado." : "Nenhum profissional assumiu este atendimento.")
        : h("ul.lista-simples", a.equipe.map((p) => h("li",
            h("div", h("strong", p.nome), h("span.tabela__secundario", [p.especialidade, p.registro].filter(Boolean).join(", "))))))),

    h("section.secao-detalhe",
      h("h3", "Procedimentos"),
      a.procedimentos.length === 0
        ? h("p.texto-suave", "Nenhum procedimento solicitado.")
        : h("ul.lista-simples", a.procedimentos.map((p) => h("li",
            h("div",
              h("strong", p.nome),
              h("span.tabela__secundario", [p.tipo, minutos(p.duracaoMin), p.responsavel].filter(Boolean).join(", "))),
            h(`span.procedimento__estado.procedimento__estado--${p.executado ? "feito" : "pendente"}`, { style: "margin-left:auto" },
              p.executado ? "Realizado" : "Pendente"))))),

    receitas.length > 0 && h("section.secao-detalhe",
      h("h3", "Receitas emitidas"),
      receitas.map(cartaoReceita)),

    acoes.length > 0 && h("div.acoes-detalhe", acoes),
  ], { largo: true });
}

function dialogoPrioridade(a, depois) {
  abrirDialogo("Alterar classificação de risco", formulario({
    rotulo: "Salvar classificação",
    campos: [
      h("p.texto-suave", `${a.paciente.nome}. A fila é reorganizada na hora.`),
      escolhaRisco("prioridade", a.prioridade),
    ],
    aoEnviar: async (dados) => {
      await api.post(`/atendimentos/${a.id}/prioridade`, { prioridade: Number(dados.prioridade) });
      avisar(`Classificação alterada para ${RISCOS[dados.prioridade]}.`);
      await depois();
    },
  }));
}

async function dialogoTransferir(a, depois) {
  const setores = await executar(() => api.get("/setores"));
  if (!setores) return;
  abrirDialogo("Transferir de setor", formulario({
    rotulo: "Transferir",
    campos: [
      h("p.texto-suave", `${a.paciente.nome} está em ${a.setor?.nome ?? "nenhum setor"}.`),
      campoSelecao("Novo setor", "setorId", [
        ["0", "Recomendado pelo sistema (menor lotação)"],
        ...setores.filter((s) => s.id !== a.setor?.id).map((s) => [s.id, `${s.nome} (${s.lotacao}/${s.capacidade} leitos)`]),
      ]),
    ],
    aoEnviar: async (dados) => {
      const r = await api.post(`/atendimentos/${a.id}/transferir`, { setorId: Number(dados.setorId) });
      avisar(`Transferido para ${r.setor?.nome}.`);
      await depois();
    },
  }));
}

function dialogoProcedimento(a, depois) {
  abrirDialogo("Solicitar procedimento", formulario({
    colunas: true,
    rotulo: "Solicitar",
    campos: [
      campo("Nome", "nome", { obrigatorio: true, inteiro: true, placeholder: "Ex.: Raio-X de tórax" }),
      campoSelecao("Tipo", "tipo", [["Exame", "Exame"], ["Consulta", "Consulta"], ["Cirurgia", "Cirurgia"], ["Medicação", "Medicação"], ["Curativo", "Curativo"]]),
      campo("Duração (min)", "duracaoMin", { tipo: "number", valor: "20", min: "1" }),
      campoTexto("Descrição", "descricao"),
    ],
    aoEnviar: async (dados) => {
      await api.post(`/atendimentos/${a.id}/procedimentos`, { ...dados, duracaoMin: Number(dados.duracaoMin) });
      avisar("Procedimento solicitado.");
      await depois();
    },
  }));
}

async function dialogoReceita(a, depois) {
  const medicamentos = await executar(() => api.get("/medicamentos"));
  if (!medicamentos) return;
  const opcoes = medicamentos.map((m) => [m.id, m.nome]);
  const lista = h("div.itens-receita");

  const novaLinha = () => {
    const linha = h("div.item-receita",
      campoSelecao("Medicamento", "medicamentoId", opcoes),
      campo("Dosagem", "dosagem", { placeholder: "500 mg" }),
      campo("Qtd.", "quantidade", { tipo: "number", valor: "1", min: "1" }),
      campo("Modo de uso", "uso", { placeholder: "1 comprimido a cada 8 h" }),
      h("button.botao-icone", { type: "button", "aria-label": "Remover item", onclick: () => { if (lista.children.length > 1) linha.remove(); } },
        h("span", { "aria-hidden": "true" }, "×")));
    lista.append(linha);
  };
  novaLinha();

  abrirDialogo("Emitir receita", formulario({
    rotulo: "Emitir receita",
    campos: [
      h("p.texto-suave", `Para ${a.paciente.nome}. Depois de emitida, a receita não pode ser alterada.`),
      lista,
      h("div", botaoPequeno("Adicionar medicamento", novaLinha)),
      campoTexto("Orientações e observações", "observacoes"),
    ],
    aoEnviar: async (dados, form) => {
      const itens = [...form.querySelectorAll(".item-receita")].map((linha) => ({
        medicamentoId: Number(linha.querySelector("[name=medicamentoId]").value),
        dosagem: linha.querySelector("[name=dosagem]").value,
        quantidade: Number(linha.querySelector("[name=quantidade]").value),
        uso: linha.querySelector("[name=uso]").value,
      }));
      await api.post(`/atendimentos/${a.id}/receitas`, { observacoes: dados.observacoes, itens });
      avisar("Receita emitida.");
      await depois();
    },
  }), { largo: true });
}

export function cartaoReceita(r) {
  return h("article.receita",
    h("div.receita__topo",
      h("h4", `Receita #${r.id}`),
      h("span.texto-suave.texto-pequeno", dataCurta(r.data)),
      h("span", { style: "margin-left:auto" }, botaoPequeno("Imprimir", () => imprimirReceita(r)))),
    h("p.texto-pequeno.texto-suave",
      [r.paciente && `Paciente: ${r.paciente.nome}`, r.medico && `Prescrito por ${r.medico.nome}, ${r.medico.registro}`].filter(Boolean).join(". ")),
    h("ul.receita__itens", r.itens.map((i) => h("li",
      h("strong", `${i.medicamento} ${i.dosagem}`),
      h("span.texto-suave.texto-pequeno", `${i.uso}. Quantidade: ${i.quantidade}`)))),
    r.observacoes && h("p.receita__obs", r.observacoes));
}

function imprimirReceita(r) {
  const janela = window.open("", "_blank", "width=720,height=800");
  if (!janela) {
    avisar("Permita janelas pop-up para imprimir a receita.", "erro");
    return;
  }
  const pre = janela.document.createElement("pre");
  pre.style.cssText = "font:15px/1.6 ui-monospace,Consolas,monospace;padding:32px";
  pre.textContent = `${estado.hospital?.nome ?? ""}\n\n${r.texto}`;
  janela.document.title = `Receita ${r.id}`;
  janela.document.body.append(pre);
  janela.print();
}

/** Detalhe de um paciente */
export async function abrirPaciente(id) {
  const p = await executar(() => api.get(`/pacientes/${id}`));
  if (!p) return;
  const recarregar = async () => { await aposAcao(); await abrirPaciente(id); };

  const acoes = [];
  if (ehAtendente() && !p.atendimentoAtual) {
    acoes.push(botao("Abrir atendimento", () => dialogoNovoAtendimento(p.id, recarregar)));
  }
  if (ehAtendente() && !p.acompanhante) {
    acoes.push(botao("Registrar acompanhante", () => dialogoAcompanhante(p, recarregar), ".botao--secundario"));
  }
  if (ehProfissional() && !p.leito) {
    acoes.push(botao("Internar em leito", () => dialogoInternar(p, recarregar), ".botao--secundario"));
  }

  abrirDialogo(p.nome, [
    h("dl.ficha-detalhe",
      h("div", h("dt", "CPF"), h("dd.numero", p.cpf)),
      h("div", h("dt", "Idade"), h("dd", `${p.idade} anos`)),
      h("div", h("dt", "Classificação atual"), h("dd", p.atendimentoAtual ? tagRisco(p.atendimentoAtual.prioridade) : "—")),
      h("div", h("dt", "Leito"), h("dd", p.leito ? `Leito #${p.leito.id}, ${p.leito.setor}` : "Não internado")),
      h("div", h("dt", "Acompanhante"), h("dd", p.acompanhante ? `${p.acompanhante.nome} (${p.acompanhante.parentesco})` : "Nenhum"))),

    h("section.secao-detalhe",
      h("h3", "Atendimentos"),
      p.atendimentos.length === 0
        ? h("p.texto-suave", "Nenhum atendimento registrado.")
        : h("ul.lista-simples", p.atendimentos.map((a) => h("li",
            h("div", h("strong", `#${a.id} em ${a.setor?.nome ?? "setor removido"}`), h("span.tabela__secundario", dataCurta(a.data))),
            tagRisco(a.prioridade),
            etiquetaStatus(a.status),
            h("span.acoes-linha", botaoPequeno("Abrir", () => abrirAtendimento(a.id))))))),

    h("section.secao-detalhe",
      h("h3", "Receitas"),
      p.receitas.length === 0 ? h("p.texto-suave", "Nenhuma receita emitida.") : p.receitas.map(cartaoReceita)),

    acoes.length > 0 && h("div.acoes-detalhe", acoes),
  ], { largo: true });
}

async function dialogoNovoAtendimento(pacienteId, depois = aposAcao) {
  const [pacientes, setores] = await Promise.all([
    executar(() => api.get("/pacientes")),
    executar(() => api.get("/setores")),
  ]);
  if (!pacientes || !setores) return;
  // Só aparece quem não tem atendimento aberto; quem chega pela primeira vez é cadastrado aqui mesmo
  const disponiveis = pacientes.filter((p) => !p.atendimentoAtual);
  const cadastrarEContinuar = () => dialogoCadastrarPaciente((p) => dialogoNovoAtendimento(p.id, depois));
  if (disponiveis.length === 0) {
    avisar("Todos os pacientes cadastrados já estão em atendimento. Cadastre o novo paciente.");
    cadastrarEContinuar();
    return;
  }

  abrirDialogo("Novo atendimento", formulario({
    colunas: true,
    rotulo: "Encaminhar para a fila",
    campos: [
      campoSelecao("Paciente", "pacienteId", disponiveis.map((p) => [p.id, `${p.nome} (${p.idade} anos)`]), {
        valor: pacienteId ?? "", inteiro: true,
        ajuda: "Aparecem só os pacientes sem atendimento em andamento.",
      }),
      h("div.inteiro", botaoPequeno("Cadastrar novo paciente", cadastrarEContinuar)),
      escolhaRisco("prioridade", 3),
      campoSelecao("Setor", "setorId", [
        ["0", "Recomendado pelo sistema"],
        ...setores.map((s) => [s.id, `${s.nome} (fila: ${s.filaTamanho})`]),
      ], { ajuda: "A recomendação escolhe o setor com menor lotação e, para casos graves, com leito livre." }),
      campo("Tempo estimado (min)", "tempoEstimadoMin", { tipo: "number", valor: "20", min: "1" }),
    ],
    aoEnviar: async (dados) => {
      const a = await api.post("/atendimentos", {
        pacienteId: Number(dados.pacienteId),
        setorId: Number(dados.setorId),
        prioridade: Number(dados.prioridade),
        tempoEstimadoMin: Number(dados.tempoEstimadoMin),
      });
      fecharDialogo();
      avisar(`${a.paciente.nome} entrou na fila de ${a.setor.nome} em ${ordinal(a.posicaoFila)} lugar.`);
      await depois();
    },
  }), { largo: true });
}

/** depois: o que fazer com o paciente recém-cadastrado (padrão: abrir a ficha dele) */
function dialogoCadastrarPaciente(depois = (p) => abrirPaciente(p.id)) {
  abrirDialogo("Cadastrar paciente", formulario({
    colunas: true,
    rotulo: "Cadastrar paciente",
    campos: [
      campo("Nome completo", "nome", { obrigatorio: true, inteiro: true, autocomplete: "off" }),
      campo("CPF", "cpf", { obrigatorio: true, placeholder: "000.000.000-00", inputmode: "numeric", autocomplete: "off" }),
      campo("Idade", "idade", { tipo: "number", min: "0", max: "130", obrigatorio: true }),
    ],
    aoEnviar: async (dados) => {
      const p = await api.post("/pacientes", { ...dados, idade: dados.idade === "" ? -1 : Number(dados.idade) });
      avisar(`${p.nome} cadastrado.`);
      await aposAcao();
      await depois(p);
    },
  }));
}

function dialogoAcompanhante(p, depois) {
  abrirDialogo(`Acompanhante de ${p.nome}`, formulario({
    colunas: true,
    rotulo: "Registrar acompanhante",
    campos: [
      campo("Nome completo", "nome", { obrigatorio: true, inteiro: true }),
      campo("CPF", "cpf", { obrigatorio: true, placeholder: "000.000.000-00" }),
      campo("Idade", "idade", { tipo: "number", min: "0", obrigatorio: true }),
      campo("Parentesco", "parentesco", { obrigatorio: true, inteiro: true, placeholder: "Ex.: Mãe, filho, cônjuge" }),
    ],
    aoEnviar: async (dados) => {
      await api.post(`/pacientes/${p.id}/acompanhante`, { ...dados, idade: dados.idade === "" ? -1 : Number(dados.idade) });
      avisar("Acompanhante registrado. Ele já pode entrar para acompanhar o paciente.");
      await depois();
    },
  }));
}

async function dialogoInternar(p, depois) {
  const setores = await executar(() => api.get("/setores"));
  if (!setores) return;
  const opcoes = setores.flatMap((s) => s.leitos.filter((l) => l.status === "DISPONIVEL").map((l) => [l.id, `${s.nome}, leito ${l.numero}`]));
  if (opcoes.length === 0) {
    avisar("Não há leitos livres no momento.", "erro");
    return;
  }
  abrirDialogo(`Internar ${p.nome}`, formulario({
    rotulo: "Internar",
    campos: [campoSelecao("Leito livre", "leitoId", opcoes)],
    aoEnviar: async (dados) => {
      await api.post(`/leitos/${dados.leitoId}/alocar`, { pacienteId: p.id });
      avisar(`${p.nome} internado.`);
      await depois();
    },
  }));
}

// ====================================================================== Painel

async function telaPainel() {
  const d = await api.get("/painel");
  const primeiro = primeiroNome(estado.usuario.nome);

  const indicadores = h("section.indicadores", { "aria-label": "Situação agora" },
    h("div.indicador", h("div.indicador__valor", d.aguardando), h("div.indicador__rotulo", "Aguardando na fila")),
    h("div.indicador", h("div.indicador__valor", d.emAtendimento), h("div.indicador__rotulo", "Em atendimento")),
    h("div.indicador", h("div.indicador__valor", d.leitosOcupados, h("small", ` / ${d.leitosTotal}`)), h("div.indicador__rotulo", "Leitos ocupados ou bloqueados")),
    h("div.indicador", h("div.indicador__valor", d.finalizados), h("div.indicador__rotulo", "Atendimentos concluídos")));

  const ocupacao = h("ul.ocupacao", d.setores.map((s) => h(`li.ocupacao__linha${s.sobrecarga ? ".ocupacao__linha--alerta" : ""}`,
    h("span", s.nome),
    h("strong.numero", `${s.lotacao}/${s.capacidade}`),
    h("div.ocupacao__barra", { role: "img", "aria-label": `${Math.round(s.ocupacaoPercentual)}% ocupado` },
      h("span", { style: `width:${Math.min(100, s.ocupacaoPercentual)}%` })))));

  const alertas = d.alertas.length === 0
    ? vazio("Nenhum aviso por enquanto.")
    : h("ul.alertas", d.alertas.map((texto) => {
        const [, tipo, msg] = texto.match(/^\[([^\]]+)\]\s*(.*)$/) ?? [null, "Aviso", texto];
        return h("li", h("strong", rotuloAviso(tipo)), msg);
      }));

  return {
    titulo: `${saudacao()}, ${primeiro}`,
    subtitulo: `${d.hospital.nome}. Atualizado às ${d.atualizadoEm.split(" ")[1]}.`,
    acoes: ehAtendente() ? [botao("Novo atendimento", () => dialogoNovoAtendimento())]
      : ehAdmin() ? [botao("Abrir simulação", () => { location.hash = "#/simulacao"; }, ".botao--secundario")] : [],
    conteudo: [
      indicadores,
      h("div.grade-painel",
        h("div.coluna",
          painel("Filas por classificação de risco", {
            subtitulo: "Quem está na frente é atendido primeiro.",
            acao: botaoPequeno("Ver todas as filas", () => { location.hash = "#/filas"; }),
            corpo: quadroFilas(d.filas, { compacto: true, limite: 4 }),
          })),
        h("div.coluna",
          painel("Ocupação de leitos", { semCorpo: true, corpo: ocupacao }),
          painel("Avisos recentes", { semCorpo: true, corpo: alertas }))),
    ],
  };
}

function rotuloAviso(tipo) {
  const mapa = {
    "CHAMADA": "Chamada",
    "ALERTA DE SOBRECARGA": "Alerta de sobrecarga",
    "Mudanca de Setor": "Mudança de setor",
    "Notificacao Direta": "Aviso",
  };
  return mapa[tipo] ?? tipo;
}

function quadroFilas(filas, { compacto = false, limite = Infinity } = {}) {
  return h(`div.quadro${compacto ? ".quadro--compacto" : ""}`, filas.map((f) => {
    const itens = f.itens.slice(0, limite);
    const restantes = f.itens.length - itens.length;
    return h("section.coluna-fila", { "aria-label": `Fila de ${f.setor.nome}` },
      h("header.coluna-fila__cabecalho",
        h("h3", f.setor.nome),
        h("span.numero", f.tamanho === 1 ? "1 aguardando" : `${f.tamanho} aguardando`)),
      f.gargalo && h("p.coluna-fila__diagnostico", f.diagnostico),
      !compacto && ehAtendente() && f.tamanho > 0 && h("div",
        botaoPequeno("Chamar próximo", () => chamarProximo(f.setor), "")),
      !compacto && ehProfissional() && f.tamanho > 0 && h("div",
        botaoPequeno("Atender próximo", () => atenderProximo(f.setor), "")),
      itens.length === 0 && h("p.coluna-fila__vazia", "Ninguém aguardando."),
      itens.map((a, i) => h(`button.ficha${i === 0 ? ".ficha--primeiro" : ""}`,
        { type: "button", dataset: { risco: a.prioridade }, onclick: () => abrirAtendimento(a.id) },
        h("span.ficha__posicao", a.posicaoFila),
        h("span.ficha__nome", a.paciente.nome),
        h("span.ficha__meta",
          h("span", RISCOS[a.prioridade]),
          h("span", i === 0 ? "Próximo" : `Espera ${minutos(a.esperaEstimadaMin)}`)))),
      restantes > 0 && h("p.coluna-fila__vazia", `e mais ${restantes}`));
  }));
}

async function chamarProximo(setor) {
  const a = await executar(() => api.post(`/setores/${setor.id}/chamar`));
  if (!a) return;
  avisar(`${a.paciente.nome} foi chamado para ${setor.nome}.`);
  await aposAcao();
}

async function atenderProximo(setor) {
  const a = await executar(() => api.post(`/setores/${setor.id}/atender`));
  if (!a) return;
  avisar(`Atendimento de ${a.paciente.nome} iniciado.`);
  await aposAcao();
  await abrirAtendimento(a.id);
}

// ====================================================================== Filas

async function telaFilas() {
  const filas = await api.get("/filas");
  const total = filas.reduce((soma, f) => soma + f.tamanho, 0);
  return {
    subtitulo: total === 0 ? "Nenhum paciente aguardando." : `${total} ${total === 1 ? "paciente aguardando" : "pacientes aguardando"}. A ordem segue a classificação de risco e, no empate, a chegada.`,
    acoes: ehAtendente() ? [botao("Novo atendimento", () => dialogoNovoAtendimento())] : [],
    conteudo: quadroFilas(filas),
  };
}

// ====================================================================== Atendimentos

const FILTROS_ATENDIMENTO = [
  ["todos", "Todos"],
  ["EM_ESPERA", "Aguardando"],
  ["EM_ATENDIMENTO", "Em atendimento"],
  ["FINALIZADO", "Finalizados"],
  ["CANCELADO", "Desistências"],
];

async function telaAtendimentos() {
  const lista = await api.get("/atendimentos");
  const corpoTabela = h("tbody");

  const preencher = () => {
    const termo = estado.buscaAtendimentos.toLowerCase();
    const filtrados = lista.filter((a) =>
      (estado.filtroAtendimentos === "todos" || a.status === estado.filtroAtendimentos) &&
      (!termo || a.paciente?.nome.toLowerCase().includes(termo)));
    corpoTabela.replaceChildren(...(filtrados.length === 0
      ? [h("tr", h("td", { colspan: 6 }, vazio("Nenhum atendimento encontrado.")))]
      : filtrados.map((a) => h("tr.clicavel", { onclick: () => abrirAtendimento(a.id), tabindex: 0, onkeydown: (e) => { if (e.key === "Enter") abrirAtendimento(a.id); } },
          h("td.numero", `#${a.id}`),
          h("td", h("strong", a.paciente?.nome ?? "—"), h("span.tabela__secundario", dataCurta(a.data))),
          h("td", tagRisco(a.prioridade)),
          h("td", a.setor?.nome ?? "—"),
          h("td", etiquetaStatus(a.status)),
          h("td", a.equipe.map((p) => p.nome).join(", ") || h("span.texto-suave", "—"))))));
  };

  const filtros = h("div.filtros", FILTROS_ATENDIMENTO.map(([valor, texto]) =>
    h("button.filtro", {
      type: "button", "aria-pressed": String(estado.filtroAtendimentos === valor),
      onclick: (e) => {
        estado.filtroAtendimentos = valor;
        filtros.querySelectorAll(".filtro").forEach((b) => b.setAttribute("aria-pressed", "false"));
        e.currentTarget.setAttribute("aria-pressed", "true");
        preencher();
      },
    }, texto)));
  const busca = h("input.busca", {
    type: "search", placeholder: "Buscar por paciente", value: estado.buscaAtendimentos, "aria-label": "Buscar por paciente",
    oninput: (e) => { estado.buscaAtendimentos = e.target.value; preencher(); },
  });
  preencher();

  return {
    subtitulo: `${lista.length} atendimentos registrados.`,
    acoes: ehAtendente() ? [botao("Novo atendimento", () => dialogoNovoAtendimento())] : [],
    conteudo: [
      h("div", { style: "display:flex;gap:1rem;flex-wrap:wrap;align-items:center" }, filtros, h("div", { style: "margin-left:auto" }, busca)),
      h("section.painel.tabela-rolagem",
        h("table.tabela",
          h("thead", h("tr", ["Nº", "Paciente", "Classificação", "Setor", "Situação", "Equipe"].map((t) => h("th", { scope: "col" }, t)))),
          corpoTabela)),
    ],
  };
}

// ====================================================================== Pacientes

async function telaPacientes() {
  const lista = await api.get("/pacientes");
  const corpoTabela = h("tbody");

  const preencher = () => {
    const termo = estado.buscaPacientes.toLowerCase();
    const filtrados = lista.filter((p) => !termo || p.nome.toLowerCase().includes(termo) || p.cpf.replace(/\D/g, "").includes(termo.replace(/\D/g, "") || "§"));
    corpoTabela.replaceChildren(...(filtrados.length === 0
      ? [h("tr", h("td", { colspan: 5 }, vazio("Nenhum paciente encontrado.")))]
      : filtrados.map((p) => {
          const a = p.atendimentoAtual;
          return h("tr.clicavel", { onclick: () => abrirPaciente(p.id), tabindex: 0, onkeydown: (e) => { if (e.key === "Enter") abrirPaciente(p.id); } },
            h("td", h("strong", p.nome), h("span.tabela__secundario.numero", p.cpf)),
            h("td.numero", `${p.idade} anos`),
            h("td", a ? [etiquetaStatus(a.status), " ", tagRisco(a.prioridade)] : h("span.texto-suave", "Sem atendimento aberto")),
            h("td", p.leito ? `Leito #${p.leito.id}, ${p.leito.setor}` : (a?.setor?.nome ?? "—")),
            h("td", p.acompanhante ? `${p.acompanhante.nome} (${p.acompanhante.parentesco})` : h("span.texto-suave", "—")));
        })));
  };

  const busca = h("input.busca", {
    type: "search", placeholder: "Buscar por nome ou CPF", value: estado.buscaPacientes, "aria-label": "Buscar por nome ou CPF",
    oninput: (e) => { estado.buscaPacientes = e.target.value; preencher(); },
  });
  preencher();

  return {
    subtitulo: `${lista.length} pacientes cadastrados.`,
    acoes: ehAtendente() ? [botao("Cadastrar paciente", () => dialogoCadastrarPaciente())] : [],
    conteudo: [
      h("div", busca),
      h("section.painel.tabela-rolagem",
        h("table.tabela",
          h("thead", h("tr", ["Paciente", "Idade", "Situação", "Local", "Acompanhante"].map((t) => h("th", { scope: "col" }, t)))),
          corpoTabela)),
    ],
  };
}

// ====================================================================== Leitos e setores

async function telaLeitos() {
  const setores = await api.get("/setores");
  const total = setores.reduce((s, x) => s + x.capacidade, 0);
  const livres = setores.reduce((s, x) => s + x.leitosDisponiveis, 0);

  const legenda = h("div.legenda",
    h("span", h("i", { style: "background:var(--livre)" }), "Livre"),
    h("span", h("i", { style: "background:var(--ocupado)" }), "Ocupado"),
    h("span", h("i", { style: "background:var(--bloqueado)" }), "Bloqueado"));

  return {
    subtitulo: `${livres} de ${total} leitos livres agora.`,
    acoes: ehAdmin() ? [botao("Novo setor", dialogoNovoSetor)] : [],
    conteudo: [
      legenda,
      setores.length === 0 ? vazio("Nenhum setor cadastrado.") : setores.map(blocoSetor),
    ],
  };
}

function blocoSetor(s) {
  const acoesAdmin = ehAdmin() && h("div", { style: "display:flex;gap:.375rem;flex-wrap:wrap" },
    botaoPequeno("Adicionar leito", async () => {
      if (await executar(() => api.post(`/setores/${s.id}/leitos`), "Leito adicionado.")) await aposAcao();
    }),
    botaoPequeno("Adicionar especialidade", () => dialogoEspecialidade(s)),
    botaoPequeno("Remover setor", async () => {
      if (!await confirmar("Remover setor", `O setor ${s.nome}, seus leitos e recursos serão apagados. Só é possível remover um setor sem fila, sem leitos ocupados e sem atendimentos em andamento.`, "Remover setor", true)) return;
      if (await executar(() => api.del(`/setores/${s.id}`), "Setor removido.")) await aposAcao();
    }, ".botao--perigo"));

  return h("section.painel.setor-bloco",
    h("header.painel__cabecalho",
      h("div",
        h("div.setor-bloco__titulo", h("h2", s.nome),
          h(`span.complexidade.complexidade--${s.complexidade}`, COMPLEXIDADES[s.complexidade] ?? s.complexidade)),
        h("p.texto-suave", s.descricao)),
      acoesAdmin),
    h("div.setor-bloco__info",
      h("span", h("strong.numero", `${s.lotacao}/${s.capacidade}`), " leitos ocupados ou bloqueados"),
      h("span", h("strong.numero", s.filaTamanho), " na fila"),
      s.sobrecarga && h("span.etiqueta.etiqueta--alerta", "Lotação acima do limite")),
    s.leitos.length === 0 ? vazio("Este setor ainda não tem leitos.") :
      h("div.leitos", s.leitos.map((l) => h(`button.leito.leito--${l.status}`, { type: "button", onclick: () => dialogoLeito(s, l) },
        h("span.leito__numero", `Leito ${String(l.numero).padStart(2, "0")}`),
        l.paciente ? h("span.leito__paciente", l.paciente.nome) : h("span.leito__estado", ESTADOS_LEITO[l.status])))),
    s.especialidades.length > 0 && h("div.lista-especialidades",
      s.especialidades.map((e) => h("span.etiqueta", { title: e.descricao }, e.nome))));
}

async function dialogoLeito(setor, leito) {
  const titulo = `${setor.nome}, leito ${String(leito.numero).padStart(2, "0")}`;
  const acaoLeito = (acao, corpo, mensagem) => async () => {
    if (await executar(() => api.post(`/leitos/${leito.id}/${acao}`, corpo), mensagem)) {
      fecharDialogo();
      await aposAcao();
    }
  };

  const conteudo = [h("p", h("strong", "Situação: "), ESTADOS_LEITO[leito.status])];
  const acoes = [];

  if (leito.status === "OCUPADO") {
    conteudo.push(h("p", h("strong", "Paciente: "), leito.paciente.nome));
    acoes.push(botao("Ver paciente", () => abrirPaciente(leito.paciente.id), ".botao--secundario"));
    if (ehProfissional()) acoes.push(botao("Dar alta do leito", acaoLeito("liberar", {}, "Leito liberado.")));
  }
  if (leito.status === "DISPONIVEL") {
    if (ehProfissional()) {
      const pacientes = await executar(() => api.get("/pacientes"));
      if (!pacientes) return;
      const semLeito = pacientes.filter((p) => !p.leito);
      if (semLeito.length > 0) {
        abrirDialogo(titulo, formulario({
          rotulo: "Internar paciente",
          campos: [
            h("p.texto-suave", "Leito livre. Escolha o paciente que será internado."),
            campoSelecao("Paciente", "pacienteId", semLeito.map((p) => [p.id, p.nome])),
          ],
          aoEnviar: async (dados) => {
            await api.post(`/leitos/${leito.id}/alocar`, { pacienteId: Number(dados.pacienteId) });
            fecharDialogo();
            avisar("Paciente internado.");
            await aposAcao();
          },
        }));
        return;
      }
    }
    if (ehAdmin()) acoes.push(botao("Bloquear leito", acaoLeito("bloquear", {}, "Leito bloqueado."), ".botao--secundario"));
  }
  if (leito.status === "BLOQUEADO" && ehAdmin()) {
    acoes.push(botao("Desbloquear leito", acaoLeito("desbloquear", {}, "Leito liberado para uso.")));
  }
  if (acoes.length === 0) {
    conteudo.push(h("p.texto-suave", { style: "margin-top:.75rem" }, "Seu perfil não tem ações para este leito."));
  }
  abrirDialogo(titulo, [conteudo, acoes.length > 0 && h("div.acoes-detalhe", acoes)]);
}

function dialogoNovoSetor() {
  abrirDialogo("Novo setor", formulario({
    colunas: true,
    rotulo: "Criar setor",
    campos: [
      campo("Nome", "nome", { obrigatorio: true, inteiro: true, placeholder: "Ex.: Ortopedia" }),
      campo("Descrição", "descricao", { inteiro: true }),
      campoSelecao("Complexidade", "complexidade",
        [["BAIXA", "Baixa (ex.: Clínica Médica, Ambulatório)"], ["MEDIA", "Média (ex.: Pronto-Socorro, Pediatria)"], ["ALTA", "Alta (ex.: UTI)"]],
        { valor: "MEDIA", ajuda: "O GerenciadorFluxo cruza a complexidade do setor com a prioridade do paciente." }),
      campo("Quantidade de leitos", "leitos", { tipo: "number", valor: "4", min: "0", max: "100" }),
    ],
    aoEnviar: async (dados) => {
      await api.post("/setores", { ...dados, leitos: Number(dados.leitos) });
      fecharDialogo();
      avisar(`Setor ${dados.nome} criado com fila própria.`);
      await aposAcao();
    },
  }));
}

function dialogoEspecialidade(setor) {
  abrirDialogo(`Especialidade em ${setor.nome}`, formulario({
    rotulo: "Adicionar especialidade",
    campos: [campo("Nome", "nome", { obrigatorio: true }), campo("Descrição", "descricao")],
    aoEnviar: async (dados) => {
      await api.post(`/setores/${setor.id}/especialidades`, dados);
      fecharDialogo();
      avisar("Especialidade adicionada.");
      await aposAcao();
    },
  }));
}

// ====================================================================== Recursos

async function telaRecursos() {
  const setores = await api.get("/setores");
  const podeUsar = ehProfissional() || ehAdmin();

  const linhaRecurso = (r) => {
    const acoes = [];
    if (r.tipo === "equipamento") {
      const operar = (acao, mensagem) => async () => {
        if (await executar(() => api.post(`/recursos/${r.id}/equipamento`, { acao }), mensagem)) await aposAcao();
      };
      if (podeUsar && r.status === "DISPONIVEL") acoes.push(botaoPequeno("Reservar", operar("reservar", `${r.nome} reservado.`)));
      if (podeUsar && r.status === "EM_USO") acoes.push(botaoPequeno("Liberar", operar("liberar", `${r.nome} liberado.`)));
      if (ehAdmin() && r.status === "DISPONIVEL") acoes.push(botaoPequeno("Enviar para manutenção", operar("iniciarManutencao", "Manutenção iniciada.")));
      if (ehAdmin() && r.status === "EM_MANUTENCAO") acoes.push(botaoPequeno("Concluir manutenção", operar("finalizarManutencao", "Equipamento disponível.")));
    } else {
      if (podeUsar) acoes.push(botaoPequeno("Retirar", () => dialogoMaterial(r, "retirar")));
      if (ehAdmin()) acoes.push(botaoPequeno("Reabastecer", () => dialogoMaterial(r, "reabastecer")));
    }
    const situacao = r.tipo === "equipamento"
      ? h(`span.etiqueta${r.status === "DISPONIVEL" ? ".etiqueta--finalizado" : r.status === "EM_USO" ? ".etiqueta--atendimento" : ".etiqueta--cancelado"}`, ESTADOS_EQUIPAMENTO[r.status])
      : h("span.numero", h("strong", formatarQuantidade(r.quantidade)), ` ${r.unidade}`);
    return h("tr",
      h("td", h("strong", r.nome), r.descricao && h("span.tabela__secundario", r.descricao)),
      h("td", r.tipo === "equipamento" ? "Equipamento" : "Material"),
      h("td", situacao),
      h("td.direita", h("div", { style: "display:inline-flex;gap:.375rem;flex-wrap:wrap;justify-content:flex-end" }, acoes)));
  };

  return {
    subtitulo: "Equipamentos e materiais de cada setor.",
    conteudo: setores.map((s) => painel(s.nome, {
      semCorpo: true,
      acao: ehAdmin() && botaoPequeno("Adicionar recurso", () => dialogoNovoRecurso(s)),
      corpo: s.recursos.length === 0 ? vazio("Nenhum recurso cadastrado neste setor.") :
        h("div.tabela-rolagem", h("table.tabela",
          h("thead", h("tr", h("th", { scope: "col" }, "Recurso"), h("th", { scope: "col" }, "Tipo"), h("th", { scope: "col" }, "Situação"), h("th.direita", { scope: "col" }, "Ações"))),
          h("tbody", s.recursos.map(linhaRecurso)))),
    })),
  };
}

function formatarQuantidade(valor) {
  return Number.isInteger(valor) ? String(valor) : valor.toLocaleString("pt-BR", { maximumFractionDigits: 2 });
}

function dialogoMaterial(r, acao) {
  const titulo = acao === "retirar" ? `Retirar ${r.nome}` : `Reabastecer ${r.nome}`;
  abrirDialogo(titulo, formulario({
    rotulo: acao === "retirar" ? "Retirar" : "Reabastecer",
    campos: [
      h("p.texto-suave", `Em estoque: ${formatarQuantidade(r.quantidade)} ${r.unidade}.`),
      campo(`Quantidade (${r.unidade})`, "quantidade", { tipo: "number", min: "0.01", step: "any", valor: "1" }),
    ],
    aoEnviar: async (dados) => {
      await api.post(`/recursos/${r.id}/material`, { acao, quantidade: Number(dados.quantidade) });
      fecharDialogo();
      avisar("Estoque atualizado.");
      await aposAcao();
    },
  }));
}

function dialogoNovoRecurso(setor) {
  const extras = h("div.formulario.formulario--colunas.inteiro", { style: "gap:1rem" },
    campo("Unidade de medida", "unidade", { placeholder: "Ex.: caixas, unidades" }),
    campo("Quantidade inicial", "quantidade", { tipo: "number", min: "0", step: "any", valor: "0" }));
  extras.hidden = true;

  abrirDialogo(`Novo recurso em ${setor.nome}`, formulario({
    colunas: true,
    rotulo: "Adicionar recurso",
    campos: [
      campoSelecao("Tipo", "tipo", [["equipamento", "Equipamento"], ["material", "Material de consumo"]], {
        inteiro: true, onchange: (e) => { extras.hidden = e.target.value !== "material"; },
      }),
      campo("Nome", "nome", { obrigatorio: true, inteiro: true }),
      campo("Descrição", "descricao", { inteiro: true }),
      extras,
    ],
    aoEnviar: async (dados) => {
      if (dados.tipo === "material") {
        await api.post(`/setores/${setor.id}/materiais`, { ...dados, quantidade: Number(dados.quantidade) });
      } else {
        await api.post(`/setores/${setor.id}/equipamentos`, dados);
      }
      fecharDialogo();
      avisar("Recurso adicionado.");
      await aposAcao();
    },
  }));
}

// ====================================================================== Equipe

async function telaEquipe() {
  const equipe = await api.get("/funcionarios");
  return {
    subtitulo: `${equipe.length} funcionários.`,
    acoes: ehAdmin() ? [botao("Cadastrar funcionário", dialogoFuncionario)] : [],
    conteudo: h("section.painel.tabela-rolagem",
      h("table.tabela",
        h("thead", h("tr", ["Nome", "Cargo", "Matrícula", "Registro", "Setor", "Especialidade"].map((t) => h("th", { scope: "col" }, t)))),
        h("tbody", equipe.map((f) => h("tr",
          h("td", h("strong", f.nome)),
          h("td", f.cargo),
          h("td.numero", f.matricula),
          h("td.numero", f.registro ?? "—"),
          h("td", f.setor?.nome ?? "—"),
          h("td", f.especialidade ?? "—")))))),
  };
}

async function dialogoFuncionario() {
  const setores = await executar(() => api.get("/setores"));
  if (!setores) return;

  const especialidade = h("select", { name: "especialidadeId" });
  const atualizarEspecialidades = (setorId) => {
    const s = setores.find((x) => String(x.id) === String(setorId));
    especialidade.replaceChildren(h("option", { value: "0" }, "Nenhuma"),
      ...(s?.especialidades ?? []).map((e) => h("option", { value: e.id }, e.nome)));
  };
  const camposProfissional = h("div.formulario.formulario--colunas.inteiro", { style: "gap:1rem" },
    campo("Registro profissional", "registro", { placeholder: "Ex.: CRM-MG 12345", ajuda: "CRM para médicos e COREN para enfermagem. Só médicos emitem receitas." }),
    h("label.campo", h("span", "Especialidade"), especialidade));
  atualizarEspecialidades(setores[0]?.id);

  abrirDialogo("Cadastrar funcionário", formulario({
    colunas: true,
    rotulo: "Cadastrar",
    campos: [
      campoSelecao("Cargo", "cargo", [["profissional", "Profissional de saúde"], ["atendente", "Atendente da recepção"]], {
        inteiro: true, onchange: (e) => { camposProfissional.hidden = e.target.value !== "profissional"; },
      }),
      campo("Nome completo", "nome", { obrigatorio: true, inteiro: true }),
      campo("CPF", "cpf", { obrigatorio: true, placeholder: "000.000.000-00" }),
      campo("Idade", "idade", { tipo: "number", min: "16", obrigatorio: true }),
      campoSelecao("Setor", "setorId", [["0", "Sem setor"], ...setores.map((s) => [s.id, s.nome])], {
        inteiro: true, valor: setores[0]?.id, onchange: (e) => atualizarEspecialidades(e.target.value),
      }),
      camposProfissional,
    ],
    aoEnviar: async (dados) => {
      const f = await api.post("/funcionarios", {
        ...dados, idade: dados.idade === "" ? -1 : Number(dados.idade),
        setorId: Number(dados.setorId), especialidadeId: Number(dados.especialidadeId ?? 0),
      });
      fecharDialogo();
      avisar(`${f.nome} cadastrado com a matrícula ${f.matricula}.`);
      await aposAcao();
    },
  }));
}

// ====================================================================== Receitas e medicamentos

async function telaReceitas() {
  const [receitas, medicamentos] = await Promise.all([api.get("/receitas"), api.get("/medicamentos")]);
  receitas.sort((a, b) => b.id - a.id);
  return {
    subtitulo: "Receitas emitidas e catálogo de medicamentos.",
    acoes: [botao("Cadastrar medicamento", dialogoMedicamento, ".botao--secundario")],
    conteudo: h("div.grade-painel",
      h("div.coluna",
        painel("Receitas emitidas", {
          subtitulo: "Para emitir, abra um atendimento em andamento.",
          corpo: receitas.length === 0 ? vazio("Nenhuma receita emitida ainda.") :
            h("div", { style: "display:flex;flex-direction:column;gap:.75rem" }, receitas.map(cartaoReceita)),
        })),
      h("div.coluna",
        painel("Medicamentos", {
          semCorpo: true,
          corpo: h("ul.alertas", medicamentos.map((m) => h("li", h("strong", m.nome), m.descricao))),
        }))),
  };
}

function dialogoMedicamento() {
  abrirDialogo("Cadastrar medicamento", formulario({
    rotulo: "Cadastrar",
    campos: [
      campo("Nome", "nome", { obrigatorio: true, placeholder: "Ex.: Cefalexina" }),
      campo("Descrição", "descricao", { placeholder: "Ex.: Antibiótico" }),
    ],
    aoEnviar: async (dados) => {
      await api.post("/medicamentos", dados);
      fecharDialogo();
      avisar("Medicamento cadastrado.");
      await aposAcao();
    },
  }));
}

// ====================================================================== Relatórios

async function telaRelatorios() {
  const tipo = estado.relatorio;
  const r = await api.get(`/relatorios/${tipo}`);

  const trocar = (novo) => () => { estado.relatorio = novo; aposAcao(); };
  const baixar = () => {
    const blob = new Blob([r.texto], { type: "text/plain;charset=utf-8" });
    const link = h("a", { href: URL.createObjectURL(blob), download: `relatorio_${tipo}.txt` });
    document.body.append(link);
    link.click();
    link.remove();
    setTimeout(() => URL.revokeObjectURL(link.href), 1000);
  };
  const exportar = async () => {
    await executar(async () => {
      const resposta = await api.post(`/relatorios/${tipo}/exportar`);
      avisar(`Arquivo salvo na pasta do programa: ${resposta.arquivo}`);
    });
  };

  return {
    subtitulo: "Gerados pela classe Relatorio a partir dos dados atuais.",
    conteudo: [
      h("div.filtros",
        h("button.filtro", { type: "button", "aria-pressed": String(tipo === "ocupacao"), onclick: trocar("ocupacao") }, "Ocupação de leitos"),
        h("button.filtro", { type: "button", "aria-pressed": String(tipo === "filas"), onclick: trocar("filas") }, "Filas de atendimento")),
      h("section.painel",
        h("header.painel__cabecalho",
          h("div", h("h2", tipo === "ocupacao" ? "Ocupação de leitos" : "Filas de atendimento"),
            h("p.texto-suave", `Gerado em ${dataCurta(r.geradoEm)}`)),
          h("div", { style: "display:flex;gap:.5rem;flex-wrap:wrap" },
            botaoPequeno("Baixar arquivo .txt", baixar),
            botaoPequeno("Salvar no servidor", exportar, ""))),
        h("pre.relatorio-texto", r.texto)),
    ],
  };
}

// ====================================================================== Notificações e auditoria

async function telaNotificacoes() {
  const lista = await api.get("/notificacoes");
  return {
    subtitulo: "Chamadas de pacientes, alertas de lotação e mudanças de setor (ServicoNotificacao).",
    conteudo: painel("Histórico", {
      semCorpo: true,
      corpo: lista.length === 0 ? vazio("Nenhuma notificação.") :
        h("ul.registro", lista.map((texto) => {
          const [, tipo, msg] = texto.match(/^\[([^\]]+)\]\s*(.*)$/) ?? [null, "Aviso", texto];
          return h("li", h("span.texto-suave", rotuloAviso(tipo)), h("span", msg));
        })),
    }),
  };
}

async function telaAuditoria() {
  const lista = await api.get("/auditoria");
  return {
    subtitulo: "Cada decisão do sistema, com quem fez e qual regra foi aplicada (RegistroAuditoria).",
    conteudo: painel(`${lista.length} registros`, {
      semCorpo: true,
      corpo: lista.length === 0 ? vazio("Nenhum registro.") :
        h("ul.registro", lista.map((texto) => {
          const m = texto.match(/^\[Log #(\d+) \| ([^\]]+)\] Acao: (.*?) \| Regra: (.*)$/);
          if (!m) return h("li", h("span"), h("span", texto));
          const [, , quando, acao, regra] = m;
          return h("li",
            h("time", dataCurta(quando.slice(0, 16))),
            h("div", acao, regra !== "Nao especificada" && h("span.registro__regra", `Regra: ${regra}`)));
        })),
    }),
  };
}

async function telaConfiguracoes() {
  const c = await api.get("/configuracao");
  return {
    subtitulo: "Limites usados pelo GerenciadorFluxo para gerar alertas.",
    conteudo: painel("Alertas de fluxo", {
      corpo: (() => {
        const form = formulario({
          colunas: true,
          rotulo: "Salvar limites",
          campos: [
            campo("Lotação para alerta (%)", "limiteLotacao", { tipo: "number", valor: c.limiteLotacao, min: "1", max: "100", ajuda: "Setores acima desse percentual não recebem novos pacientes pela recomendação automática." }),
            campo("Pacientes na fila para alerta", "limiteFila", { tipo: "number", valor: c.limiteFila, min: "1" }),
            campo("Espera máxima tolerada (min)", "limiteTempo", { tipo: "number", valor: c.limiteTempo, min: "1" }),
          ],
          aoEnviar: async (dados) => {
            await api.put("/configuracao", {
              limiteLotacao: Number(dados.limiteLotacao), limiteFila: Number(dados.limiteFila), limiteTempo: Number(dados.limiteTempo),
            });
            avisar("Limites atualizados.");
            await aposAcao();
          },
        });
        form.querySelector(".botao--secundario")?.remove();
        return form;
      })(),
    }),
  };
}

// ====================================================================== Área do paciente

async function telaMinhaArea() {
  const p = await api.get("/minha-area");
  const ehAcompanhante = estado.usuario.tipo === "acompanhante";
  const a = p.atendimentoAtual;
  const voce = ehAcompanhante ? primeiroNome(p.nome) : "Você";

  let status;
  if (!a) {
    status = h("section.status-paciente",
      h("div.status-paciente__posicao", h("strong", "—"), h("span", "sem fila")),
      h("div.status-paciente__info",
        h("h2", "Nenhum atendimento em andamento"),
        h("p.texto-suave", "Quando a recepção abrir um atendimento, a posição na fila aparece aqui.")));
  } else if (a.status === "EM_ESPERA") {
    status = h("section.status-paciente", { dataset: { risco: a.prioridade }, style: "--cor-risco: var(--risco-" + a.prioridade + ")" },
      h("div.status-paciente__posicao", h("strong", ordinal(a.posicaoFila)), h("span", "posição na fila")),
      h("div.status-paciente__info",
        h("h2", `${voce} está aguardando em ${a.setor?.nome ?? "atendimento"}`),
        h("p", `Espera estimada: `, h("strong", a.posicaoFila === 1 ? "é o próximo a ser chamado" : minutos(a.esperaEstimadaMin))),
        h("p", "Classificação de risco: ", tagRisco(a.prioridade)),
        h("p.texto-suave.texto-pequeno", "A posição é atualizada sozinha. Pacientes mais graves podem passar na frente.")));
  } else {
    status = h("section.status-paciente", { dataset: { risco: a.prioridade }, style: "--cor-risco: var(--acao)" },
      h("div.status-paciente__posicao", h("strong", "Agora"), h("span", "em atendimento")),
      h("div.status-paciente__info",
        h("h2", `${voce} está sendo atendido em ${a.setor?.nome ?? "atendimento"}`),
        p.leito && h("p", `Internado no leito #${p.leito.id} (${p.leito.setor}).`),
        h("p", "Classificação de risco: ", tagRisco(a.prioridade))));
  }

  const procedimentos = a && a.procedimentos.length > 0 && painel("Procedimentos", {
    corpo: h("ul.lista-simples", a.procedimentos.map((pr) => h("li",
      h("div", h("strong", pr.nome), h("span.tabela__secundario", pr.tipo)),
      h(`span.procedimento__estado.procedimento__estado--${pr.executado ? "feito" : "pendente"}`, { style: "margin-left:auto" },
        pr.executado ? "Realizado" : "Aguardando")))),
  });

  const equipe = a && painel("Equipe responsável", {
    corpo: a.equipe.length === 0 ? h("p.texto-suave", "A equipe aparece aqui quando o atendimento começar.") :
      h("ul.lista-simples", a.equipe.map((pr) => h("li",
        h("div", h("strong", pr.nome), h("span.tabela__secundario", [pr.especialidade, pr.registro].filter(Boolean).join(", ")))))),
  });

  const receitas = painel("Receitas e orientações", {
    subtitulo: "Disponíveis depois da alta do atendimento.",
    corpo: [
      p.receitasAguardandoAlta > 0 && h("p.texto-suave", { style: "margin-bottom:.75rem" },
        p.receitasAguardandoAlta === 1 ? "Há 1 receita que ficará disponível após a alta." : `Há ${p.receitasAguardandoAlta} receitas que ficarão disponíveis após a alta.`),
      p.receitas.length === 0 ? (p.receitasAguardandoAlta > 0 ? null : h("p.texto-suave", "Nenhuma receita por enquanto.")) :
        h("div", { style: "display:flex;flex-direction:column;gap:.75rem" }, p.receitas.map(cartaoReceita)),
    ],
  });

  const historico = painel("Histórico de atendimentos", {
    semCorpo: true,
    corpo: p.atendimentos.length === 0 ? vazio("Nenhum atendimento anterior.") :
      h("div.tabela-rolagem", h("table.tabela",
        h("thead", h("tr", ["Data", "Setor", "Classificação", "Situação"].map((t) => h("th", { scope: "col" }, t)))),
        h("tbody", p.atendimentos.map((at) => h("tr",
          h("td", dataCurta(at.data)), h("td", at.setor?.nome ?? "—"), h("td", tagRisco(at.prioridade)), h("td", etiquetaStatus(at.status))))))),
  });

  return {
    titulo: ehAcompanhante ? `Acompanhando ${p.nome}` : `Olá, ${primeiroNome(p.nome)}`,
    subtitulo: ehAcompanhante ? "Você vê apenas os dados do paciente que acompanha." : "Acompanhe seu atendimento em tempo real.",
    conteudo: [
      status,
      h("div.grade-painel",
        h("div.coluna", procedimentos, receitas, historico),
        h("div.coluna", equipe || painel("Equipe responsável", { corpo: h("p.texto-suave", "Sem atendimento em andamento.") }))),
    ],
  };
}

// ====================================================================== Simulação (administrador)

// Mesmo formato lido pelo ProcessadorLote
const LOTE_EXEMPLO = `idPaciente;nome;cpf;idade;prioridade;tempoEstimadoMin;idAtendimento;data
# Chegada simultânea após um acidente na rodovia
101;Rodrigo Alves;111.222.333-01;34;5;45;9001;2026-12-04
102;Simone Prado;111.222.333-02;29;4;30;9002;2026-12-04
103;Otávio Neves;111.222.333-03;52;4;30;9003;2026-12-04
104;Letícia Barros;111.222.333-04;19;3;20;9004;2026-12-04
105;Márcio Teles;111.222.333-05;61;3;25;9005;2026-12-04
106;Débora Lins;111.222.333-06;40;2;15;9006;2026-12-04
107;Hugo Pires;111.222.333-07;23;2;15;9007;2026-12-04
108;Vera Campos;111.222.333-08;70;1;10;9008;2026-12-04`;

const COMPLEXIDADES = { BAIXA: "Baixa complexidade", MEDIA: "Média complexidade", ALTA: "Alta complexidade" };

const SITUACAO_LEITO_SIM = { LIVRE: "Livre", REAL: "Ocupado por paciente cadastrado", SIMULADO: "Ocupado por paciente fictício" };

async function acaoSimulacao(acao, corpo, mensagem) {
  const r = await executar(() => api.post(`/simulacao/${acao}`, corpo), mensagem);
  if (r) await aposAcao();
  return r;
}

function dialogoSobrecarga(setor) {
  abrirDialogo(`Simular sobrecarga em ${setor.nome}`, formulario({
    rotulo: "Simular",
    campos: [
      h("p.texto-suave", `Pacientes fictícios ocupam leitos livres (${setor.livres} disponíveis). O GerenciadorFluxo avisa se o setor passar do limite de lotação.`),
      campo("Quantidade de pacientes", "quantidade", { tipo: "number", min: "1", max: String(Math.max(1, setor.livres)), valor: String(Math.max(1, setor.livres)) }),
    ],
    aoEnviar: async (dados) => {
      await api.post("/simulacao/sobrecarga", { setorId: setor.id, quantidade: Number(dados.quantidade) });
      fecharDialogo();
      avisar(`Sobrecarga simulada em ${setor.nome}.`);
      await aposAcao();
    },
  }));
}

// Definida pela tela de Simulação: executa a ação e redesenha só a parte que muda
let setorSimuladoAcao = acaoSimulacao;

function blocoSetorSimulado(s) {
  const temSimulado = s.leitos.some((l) => l.situacao === "SIMULADO");
  return h("li.sim-setor",
    h("div.sim-setor__topo",
      h("strong", s.nome),
      h(`span.complexidade.complexidade--${s.complexidade}`, COMPLEXIDADES[s.complexidade] ?? s.complexidade),
      h("span.numero.texto-suave", `${s.lotacao}/${s.capacidade}`),
      s.sobrecarga && h("span.etiqueta.etiqueta--alerta", "Sobrecarga")),
    h("div.ocupacao__barra", { role: "img", "aria-label": `${Math.round(s.ocupacaoPercentual)}% ocupado` },
      h("span", { style: `width:${Math.min(100, s.ocupacaoPercentual)}%;${s.sobrecarga ? "background:var(--perigo)" : ""}` })),
    h("div.sim-leitos", s.leitos.map((l) => h(`span.sim-leito.sim-leito--${l.situacao}`,
      { title: `Leito ${l.numero}: ${SITUACAO_LEITO_SIM[l.situacao]}${l.paciente ? ` (${l.paciente})` : ""}` }))),
    h("div.sim-setor__acoes",
      botaoPequeno("Simular sobrecarga", () => dialogoSobrecarga(s)),
      s.livres > 0 && botaoPequeno("Interditar setor", () => setorSimuladoAcao("disponibilidade", { setorId: s.id, disponivel: false }, `${s.nome} interditado na simulação.`)),
      temSimulado && botaoPequeno("Liberar leitos simulados", () => setorSimuladoAcao("disponibilidade", { setorId: s.id, disponivel: true }, `${s.nome} reaberto na simulação.`))));
}

// Enquanto a tela de Simulação está aberta, ela pergunta ao servidor a cada 2 s como estão
// a fila e os leitos (outras pessoas podem estar mexendo no hospital ao mesmo tempo)
let consultaSimulacao = null;

function pararConsultaSimulacao() {
  if (consultaSimulacao) clearInterval(consultaSimulacao);
  consultaSimulacao = null;
}

function baixarTexto(nomeArquivo, texto) {
  const url = URL.createObjectURL(new Blob([texto], { type: "text/plain;charset=utf-8" }));
  const link = h("a", { href: url, download: nomeArquivo });
  document.body.append(link);
  link.click();
  link.remove();
  setTimeout(() => URL.revokeObjectURL(url), 1000);
}

function imprimirTexto(titulo, texto) {
  const janela = window.open("", "_blank");
  if (!janela) { avisar("O navegador bloqueou a janela de impressão. Permita pop-ups para este site.", "erro"); return; }
  janela.document.title = titulo;
  const estilo = janela.document.createElement("style");
  estilo.textContent = "body{font:14px/1.5 system-ui,sans-serif;margin:2rem;color:#16302A}h1{font-size:1.25rem}pre{white-space:pre-wrap;font:13px/1.5 ui-monospace,Consolas,monospace}";
  const cabecalho = janela.document.createElement("h1");
  cabecalho.textContent = titulo;
  const pre = janela.document.createElement("pre");
  pre.textContent = texto;
  janela.document.head.append(estilo);
  janela.document.body.append(cabecalho, pre);
  janela.focus();
  janela.print();
}

function listaChamadas(chamadas) {
  if (chamadas.length === 0) return vazio("Ninguém foi chamado ainda. Use \"Chamar próximo\" na fila.");
  return h("ol.sim-chamadas", chamadas.map((c) => h("li", { dataset: { risco: c.prioridade } },
    h("div.sim-chamadas__topo",
      h("strong", c.paciente),
      tagRisco(c.prioridade),
      h(`span.etiqueta.etiqueta--${c.status === "EM_ATENDIMENTO" ? "atendimento" : "espera"}`,
        c.status === "EM_ATENDIMENTO" ? "Em atendimento" : "Sem leito")),
    h("span.tabela__secundario", c.setor ? `${c.setor}, leito ${String(c.leito).padStart(2, "0")}` : c.resultado))));
}

async function telaSimulacao() {
  const sim = await api.get("/simulacao");

  if (!sim.ativa) {
    pararConsultaSimulacao();
    return {
      subtitulo: "Teste cenários com o SimuladorHospitalar e o ProcessadorLote.",
      conteudo: h("section.painel.sim-vazio",
        h("div.painel__corpo",
          h("h2", "Nenhuma simulação aberta"),
          h("p.texto-suave", "Carregue um lote de pacientes (ProcessadorLote), chame os pacientes pela ordem de prioridade (o GerenciadorFluxo escolhe o setor e o leito), interdite setores, provoque sobrecarga e compare cenários (SimuladorHospitalar). A simulação tem fila própria; os pacientes fictícios ocupam leitos de verdade e aparecem nas outras telas, e ao reiniciar ou encerrar o simulador desfaz tudo. Nada da simulação é gravado no banco."),
          h("div", { style: "margin-top:1rem" },
            botao("Iniciar simulação", async () => {
              if (await executar(() => api.post("/simulacao"), "Simulação iniciada.")) await aposAcao();
            })))),
    };
  }

  // ---- Parte que muda sozinha: setores, fila, chamadas, comparação e registro
  const regiaoSetores = h("ul.sim-setores");
  const subtituloFila = h("p.texto-suave.texto-pequeno", { style: "margin:0 0 .75rem" });
  const regiaoFila = h("div");
  const regiaoChamadas = h("div");
  const regiaoComparacao = h("div");
  const regiaoRegistro = h("ul.alertas");
  const botaoChamar = botaoPequeno("Chamar próximo", async () => {
    const r = await executar(() => api.post("/simulacao/chamar", {}));
    if (!r) return;
    pintar(r.estado);
    avisar(r.resultado);
  }, "");
  let ultimaComparacao = null;

  const pintar = (estadoSim) => {
    if (!estadoSim.ativa) { pararConsultaSimulacao(); aposAcao(); return; }
    limpar(regiaoSetores, estadoSim.setores.map(blocoSetorSimulado));

    const fila = estadoSim.fila;
    subtituloFila.textContent = fila.tamanho === 0
      ? "Sem pacientes. Carregue um lote para encher a fila."
      : `${fila.tamanho} na fila, em ordem de prioridade. Último espera ${minutos(fila.esperaUltimoMin)}. ${fila.diagnostico}`;
    botaoChamar.disabled = fila.tamanho === 0;
    limpar(regiaoFila, fila.itens.length === 0
      ? vazio("A fila da simulação está vazia.")
      : h("ol.sim-fila", fila.itens.map((p, i) => h("li", { dataset: { risco: p.prioridade } },
          h("span.ficha__posicao", i + 1),
          h("div", h("strong", p.nome), h("span.tabela__secundario", `${p.idade ?? "?"} anos, atendimento de ${minutos(p.tempoMin)}`)),
          h("div.sim-fila__dir", tagRisco(p.prioridade), h("span.tabela__secundario", i === 0 ? "Próximo" : `Espera ${minutos(p.esperaMin)}`))))));

    limpar(regiaoChamadas, listaChamadas(estadoSim.chamadas));

    ultimaComparacao = estadoSim.comparacao;
    limpar(regiaoComparacao, [
      estadoSim.cenariosSalvos.length > 0 && h("p.texto-suave.texto-pequeno", { style: "margin-top:.5rem" }, `Salvos: ${estadoSim.cenariosSalvos.join(", ")}`),
      estadoSim.comparacao
        ? [h("pre.relatorio-texto.sim-comparacao", estadoSim.comparacao),
           h("div.sim-relatorio__acoes",
             botaoPequeno("Baixar relatório (.txt)", () => baixarTexto("comparacao-de-cenarios.txt", ultimaComparacao)),
             botaoPequeno("Imprimir", () => imprimirTexto("Comparação de cenários", ultimaComparacao)))]
        : h("p.texto-suave.texto-pequeno", { style: "margin-top:.5rem" }, "Salve pelo menos dois cenários para ver a comparação."),
    ]);

    limpar(regiaoRegistro, [...estadoSim.notificacoes.slice(0, 3).map((t) => h("li", h("strong", "Alerta"), t)),
      ...estadoSim.log.slice(0, 8).map((t) => h("li", t.replace(/^\[Log #\d+ \| [^\]]+\] Acao: /, "").replace(/ \| Regra: .*$/, "")))]);
  };
  pintar(sim);

  pararConsultaSimulacao();
  let consultando = false;
  consultaSimulacao = setInterval(async () => {
    if (estado.rota !== "simulacao") { pararConsultaSimulacao(); return; }
    if (consultando || dialogoAberto() || document.visibilityState !== "visible") return;
    consultando = true;
    try { pintar(await api.get("/simulacao")); } catch { /* tenta de novo em 2 s */ } finally { consultando = false; }
  }, 2000);

  // Toda ação da simulação já devolve o estado novo: a tela é atualizada na hora
  const agir = async (acao, corpo, mensagem) => {
    const r = await executar(() => api.post(`/simulacao/${acao}`, corpo), mensagem);
    if (r) pintar(r.estado);
    return r;
  };

  // ---- Parte fixa: lote, cenários
  const arquivo = h("input", { type: "file", accept: ".csv,.txt", "aria-label": "Arquivo CSV do lote" });
  const enviarCsv = async (csv) => {
    const r = await agir("lote", { csv });
    if (r) avisar(`${r.carregados} pacientes entraram na fila da simulação.`);
    arquivo.value = "";
  };
  arquivo.addEventListener("change", () => {
    const escolhido = arquivo.files[0];
    if (!escolhido) return;
    const leitor = new FileReader();
    leitor.onload = () => enviarCsv(String(leitor.result));
    leitor.readAsText(escolhido, "utf-8");
  });

  const nomeCenario = h("input.busca", { type: "text", placeholder: "Ex.: Antes do lote", "aria-label": "Nome do cenário", style: "min-width:0;flex:1" });
  const salvarCenario = async () => {
    const r = await agir("cenario", { nome: nomeCenario.value }, `Cenário "${nomeCenario.value}" salvo.`);
    if (r) nomeCenario.value = "";
  };

  const legenda = h("div.legenda",
    h("span", h("i.sim-leito.sim-leito--LIVRE"), "Livre"),
    h("span", h("i.sim-leito.sim-leito--REAL"), "Paciente cadastrado"),
    h("span", h("i.sim-leito.sim-leito--SIMULADO"), "Paciente da simulação"));

  // Ações dos setores também atualizam na hora
  setorSimuladoAcao = agir;

  return {
    titulo: "Simulação",
    subtitulo: `Cenário atual: ${sim.cenarioAtivo}. Reiniciar ou encerrar desfaz o que a simulação mudou.`,
    acoes: [
      botao("Reiniciar", async () => { if (await agir("resetar", {}, "Simulação reiniciada.")) await aposAcao(); }, ".botao--secundario"),
      botao("Encerrar simulação", async () => {
        pararConsultaSimulacao();
        if (await executar(() => api.del("/simulacao"), "Simulação encerrada.")) await aposAcao();
      }, ".botao--perigo"),
    ],
    conteudo: h("div.grade-painel",
      h("div.coluna",
        painel("Fila da simulação", { semCorpo: true, acao: botaoChamar,
          corpo: h("div", { style: "padding:0 1.25rem 1.25rem" }, subtituloFila, regiaoFila) }),
        painel("Chamados", { subtitulo: "Resultado do simularProximoAtendimento: setor escolhido, leito e status.", semCorpo: true,
          corpo: h("div", { style: "padding:0 1.25rem 1.25rem" }, regiaoChamadas) }),
        painel("Setores", { subtitulo: "Setores e leitos do hospital, com a complexidade de cada um.", acao: legenda, semCorpo: true,
          corpo: regiaoSetores })),
      h("div.coluna",
        painel("Carregar lote", {
          subtitulo: "Arquivo CSV no formato do ProcessadorLote.",
          corpo: [
            h("div.sim-lote", arquivo, botaoPequeno("Usar lote de exemplo", () => enviarCsv(LOTE_EXEMPLO))),
            h("p.texto-suave.texto-pequeno", { style: "margin-top:.5rem" },
              "Colunas: idPaciente; nome; cpf; idade; prioridade; tempoEstimadoMin; idAtendimento; data. Linhas começando com # são ignoradas. Cada lote entra na fila junto com os anteriores."),
          ],
        }),
        painel("Cenários", {
          subtitulo: "Salve o estado atual e compare os dois últimos (compararCenarios).",
          corpo: [
            h("form.sim-cenario", { onsubmit: (e) => { e.preventDefault(); salvarCenario(); } },
              nomeCenario, h("button.botao.botao--pequeno", { type: "submit" }, "Salvar cenário")),
            regiaoComparacao,
          ],
        }),
        painel("Registro da simulação", { semCorpo: true, corpo: regiaoRegistro }))),
  };
}

// ====================================================================== Registro das telas

export const TELAS = {
  "painel": { titulo: "Painel", icone: "painel", desenhar: telaPainel, atualizaSozinha: true },
  "filas": { titulo: "Filas", icone: "fila", desenhar: telaFilas, atualizaSozinha: true },
  "atendimentos": { titulo: "Atendimentos", icone: "atendimento", desenhar: telaAtendimentos },
  "pacientes": { titulo: "Pacientes", icone: "paciente", desenhar: telaPacientes },
  "leitos": { titulo: "Leitos e setores", icone: "leito", desenhar: telaLeitos },
  "recursos": { titulo: "Recursos", icone: "recurso", desenhar: telaRecursos },
  "equipe": { titulo: "Equipe", icone: "equipe", desenhar: telaEquipe },
  "receitas": { titulo: "Receitas", icone: "receita", desenhar: telaReceitas },
  "relatorios": { titulo: "Relatórios", icone: "relatorio", desenhar: telaRelatorios },
  "notificacoes": { titulo: "Notificações", icone: "sino", desenhar: telaNotificacoes, atualizaSozinha: true },
  "auditoria": { titulo: "Auditoria", icone: "auditoria", desenhar: telaAuditoria },
  "configuracoes": { titulo: "Configurações", icone: "ajustes", desenhar: telaConfiguracoes },
  "simulacao": { titulo: "Simulação", icone: "simulacao", desenhar: telaSimulacao },
  "minha-area": { titulo: "Meu atendimento", icone: "casa", desenhar: telaMinhaArea, atualizaSozinha: true },
};
