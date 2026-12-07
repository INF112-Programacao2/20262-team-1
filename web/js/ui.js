// Utilitários de interface: criação de elementos, diálogos, avisos e formatação

/**
 * Cria um elemento: h("button.botao", { onclick }, "Texto", outroElemento)
 * O primeiro argumento aceita tag, classes (.a.b) e id (#x).
 */
export function h(seletor, atributos = {}, ...filhos) {
  const ehAtributos = atributos !== null && typeof atributos === "object" && !(atributos instanceof Node) && !Array.isArray(atributos);
  if (!ehAtributos) {
    filhos.unshift(atributos);
    atributos = {};
  }
  const [, tag = "div", resto = ""] = seletor.match(/^([a-z0-9-]*)(.*)$/i);
  const el = document.createElement(tag || "div");
  for (const parte of resto.match(/[.#][^.#]+/g) ?? []) {
    if (parte[0] === ".") el.classList.add(parte.slice(1));
    else el.id = parte.slice(1);
  }
  for (const [chave, valor] of Object.entries(atributos)) {
    if (valor === undefined || valor === null || valor === false) continue;
    if (chave.startsWith("on")) el.addEventListener(chave.slice(2), valor);
    else if (chave === "dataset") Object.assign(el.dataset, valor);
    else if (chave === "html") el.innerHTML = valor;
    else if (valor === true) el.setAttribute(chave, "");
    else el.setAttribute(chave, valor);
  }
  anexar(el, filhos);
  return el;
}

function anexar(el, filhos) {
  for (const filho of filhos.flat(Infinity)) {
    if (filho === null || filho === undefined || filho === false) continue;
    el.append(filho instanceof Node ? filho : document.createTextNode(String(filho)));
  }
}

export function limpar(el, ...filhos) {
  el.replaceChildren();
  anexar(el, filhos);
  return el;
}

// ---------------------------------------------------------------- Ícones (traço simples)

const ICONES = {
  painel: "M4 13h6V4H4zM14 20h6v-9h-6zM4 20h6v-4H4zM14 8h6V4h-6z",
  fila: "M4 6h11M4 12h16M4 18h8M18 4v4M16 6h4",
  atendimento: "M9 4h6M12 4v4M5 9h14v11H5zM12 12v5M9.5 14.5h5",
  paciente: "M12 12a4 4 0 1 0 0-8 4 4 0 0 0 0 8zM4 21c0-4 3.6-6 8-6s8 2 8 6",
  leito: "M3 18V7M3 14h18v4M21 14v-2a3 3 0 0 0-3-3h-7v5M7 11.5a1.5 1.5 0 1 0 0-.01",
  recurso: "M14.7 6.3a4 4 0 0 0-5.4 5.4L3 18l3 3 6.3-6.3a4 4 0 0 0 5.4-5.4l-2.6 2.6-2.4-.6-.6-2.4z",
  equipe: "M9 11a3.5 3.5 0 1 0 0-7 3.5 3.5 0 0 0 0 7zM2.5 20c0-3.5 2.9-5.5 6.5-5.5s6.5 2 6.5 5.5M16 4.5a3.5 3.5 0 0 1 0 6.5M18 14.8c2 .6 3.5 2.3 3.5 5.2",
  receita: "M7 3h7l4 4v14H7zM14 3v4h4M10 12h5M10 16h5",
  relatorio: "M5 20V10M10 20V4M15 20v-7M20 20v-11",
  sino: "M6 16V11a6 6 0 1 1 12 0v5l2 2H4zM10 20a2 2 0 0 0 4 0",
  auditoria: "M12 3l8 3v6c0 4.5-3.4 8-8 9-4.6-1-8-4.5-8-9V6zM9 12l2 2 4-4",
  simulacao: "M9 3h6M10 3v6L4.5 18.5A1.6 1.6 0 0 0 6 21h12a1.6 1.6 0 0 0 1.5-2.5L14 9V3M7.5 15h9",
  ajustes: "M4 7h10M18 7h2M4 17h4M12 17h8M14 5v4M8 15v4",
  mais: "M12 5v14M5 12h14",
  casa: "M4 11l8-7 8 7M6 9.5V20h12V9.5",
};

export function icone(nome) {
  const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  svg.setAttribute("viewBox", "0 0 24 24");
  svg.setAttribute("aria-hidden", "true");
  const caminho = document.createElementNS("http://www.w3.org/2000/svg", "path");
  caminho.setAttribute("d", ICONES[nome] ?? ICONES.painel);
  svg.append(caminho);
  return svg;
}

// ---------------------------------------------------------------- Avisos

// A área de avisos usa popover para ficar acima de diálogos abertos
function trazerAvisosParaFrente(area) {
  if (typeof area.showPopover !== "function") return;
  try {
    if (area.matches(":popover-open")) area.hidePopover();
    if (area.children.length > 0) area.showPopover();
  } catch { /* navegador sem suporte: avisos aparecem normalmente */ }
}

export function avisar(mensagem, tipo = "ok") {
  const area = document.getElementById("avisos");
  const aviso = h(`div.aviso${tipo === "erro" ? ".aviso--erro" : ""}`, mensagem);
  area.append(aviso);
  trazerAvisosParaFrente(area);
  setTimeout(() => {
    aviso.remove();
    if (area.children.length === 0) trazerAvisosParaFrente(area);
  }, tipo === "erro" ? 6000 : 3500);
}

// ---------------------------------------------------------------- Diálogo

const dialogo = () => document.getElementById("dialogo");

export function abrirDialogo(titulo, conteudo, { largo = false } = {}) {
  const d = dialogo();
  d.classList.toggle("dialogo--largo", largo);
  document.getElementById("dialogo-titulo").textContent = titulo;
  limpar(document.getElementById("dialogo-corpo"), conteudo);
  if (!d.open) d.showModal();
  trazerAvisosParaFrente(document.getElementById("avisos"));
  return d;
}

export function fecharDialogo() {
  const d = dialogo();
  if (d.open) d.close();
}

export function dialogoAberto() {
  return dialogo().open;
}

/** Pergunta de confirmação; resolve true/false */
export function confirmar(titulo, texto, rotuloConfirmar = "Confirmar", perigoso = false) {
  return new Promise((resolver) => {
    const d = abrirDialogo(titulo, [
      h("p", texto),
      h("div.formulario__acoes", { style: "margin-top:1.25rem" },
        h("button.botao.botao--secundario", { type: "button", onclick: () => { fecharDialogo(); resolver(false); } }, "Voltar"),
        h(`button.botao${perigoso ? ".botao--perigo" : ""}`, { type: "button", onclick: () => { fecharDialogo(); resolver(true); } }, rotuloConfirmar),
      ),
    ]);
    d.addEventListener("close", () => resolver(false), { once: true });
  });
}

/**
 * Formulário com envio assíncrono: mostra o erro do servidor dentro do próprio formulário.
 * aoEnviar recebe os dados (objeto) e pode lançar erro.
 */
export function formulario({ campos, rotulo = "Salvar", aoEnviar, colunas = false }) {
  const erro = h("p.formulario__erro", { role: "alert", hidden: true });
  const botao = h("button.botao", { type: "submit" }, rotulo);
  const form = h(`form.formulario${colunas ? ".formulario--colunas" : ""}`, { novalidate: true },
    erro, campos, h("div.formulario__acoes.inteiro",
      h("button.botao.botao--secundario", { type: "button", onclick: fecharDialogo }, "Cancelar"), botao));

  form.addEventListener("submit", async (evento) => {
    evento.preventDefault();
    erro.hidden = true;
    botao.disabled = true;
    try {
      await aoEnviar(lerFormulario(form), form);
    } catch (e) {
      erro.textContent = e.message;
      erro.hidden = false;
    } finally {
      botao.disabled = false;
    }
  });
  return form;
}

export function lerFormulario(form) {
  const dados = {};
  for (const [chave, valor] of new FormData(form).entries()) dados[chave] = valor;
  return dados;
}

export function campo(rotulo, nome, { tipo = "text", valor = "", obrigatorio = false, ajuda, inteiro = false, ...extras } = {}) {
  return h(`label.campo${inteiro ? ".inteiro" : ""}`,
    h("span", rotulo),
    h("input", { type: tipo, name: nome, value: valor, required: obrigatorio, ...extras }),
    ajuda && h("small", ajuda));
}

export function campoSelecao(rotulo, nome, opcoes, { valor = "", inteiro = false, ajuda, onchange } = {}) {
  const select = h("select", { name: nome, onchange },
    opcoes.map(([v, texto]) => h("option", { value: v, selected: String(v) === String(valor) }, texto)));
  return h(`label.campo${inteiro ? ".inteiro" : ""}`, h("span", rotulo), select, ajuda && h("small", ajuda));
}

export function campoTexto(rotulo, nome, { inteiro = true } = {}) {
  return h(`label.campo${inteiro ? ".inteiro" : ""}`, h("span", rotulo), h("textarea", { name: nome }));
}

// ---------------------------------------------------------------- Classificação de risco

export const RISCOS = {
  5: "Emergência",
  4: "Muito urgente",
  3: "Urgente",
  2: "Pouco urgente",
  1: "Não urgente",
};

export function tagRisco(prioridade) {
  return h("span.risco-tag", { dataset: { risco: prioridade } }, RISCOS[prioridade] ?? "—");
}

export function escolhaRisco(nome = "prioridade", valor = 3) {
  return h("fieldset.escolha-risco.inteiro",
    h("legend", "Classificação de risco"),
    [5, 4, 3, 2, 1].map((p) => h("label", { dataset: { risco: p } },
      h("input", { type: "radio", name: nome, value: p, checked: Number(valor) === p }),
      h("span", RISCOS[p]))));
}

// ---------------------------------------------------------------- Estados

const ESTADOS = {
  EM_ESPERA: ["Aguardando", "espera"],
  EM_ATENDIMENTO: ["Em atendimento", "atendimento"],
  FINALIZADO: ["Finalizado", "finalizado"],
  CANCELADO: ["Desistência", "cancelado"],
};

export function etiquetaStatus(status) {
  const [texto, classe] = ESTADOS[status] ?? [status, ""];
  return h(`span.etiqueta.etiqueta--${classe}`, texto);
}

export const ESTADOS_LEITO = { DISPONIVEL: "Livre", OCUPADO: "Ocupado", BLOQUEADO: "Bloqueado" };
export const ESTADOS_EQUIPAMENTO = { DISPONIVEL: "Disponível", EM_USO: "Em uso", EM_MANUTENCAO: "Em manutenção" };

export function minutos(valor) {
  if (valor === null || valor === undefined) return "—";
  const m = Math.round(valor);
  if (m < 60) return `${m} min`;
  return `${Math.floor(m / 60)} h ${String(m % 60).padStart(2, "0")} min`;
}

export function dataCurta(texto) {
  if (!texto) return "—";
  const [data, hora] = texto.split(" ");
  const [ano, mes, dia] = data.split("-");
  return `${dia}/${mes}/${ano}${hora ? ` às ${hora}` : ""}`;
}

export function painel(titulo, { subtitulo, acao, corpo, semCorpo = false } = {}) {
  return h("section.painel",
    h("header.painel__cabecalho",
      h("div", h("h2", titulo), subtitulo && h("p.texto-suave", subtitulo)),
      acao),
    semCorpo ? corpo : h("div.painel__corpo", corpo));
}

export function vazio(texto) {
  return h("p.vazio", texto);
}

/** Executa uma ação da API mostrando aviso de sucesso ou erro */
export async function executar(acao, mensagemSucesso) {
  try {
    const resultado = await acao();
    if (mensagemSucesso) avisar(mensagemSucesso);
    return resultado;
  } catch (e) {
    avisar(e.message, "erro");
    return undefined;
  }
}
