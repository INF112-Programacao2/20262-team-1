// Inicialização: tela de entrada, menu de acordo com o perfil e navegação entre telas

import { api, quandoSessaoExpirar, temSessao } from "./api.js";
import { icone, limpar, avisar, dialogoAberto, fecharDialogo, h } from "./ui.js";
import { estado, TELAS } from "./telas.js";

const PAPEIS = {
  administrador: "Administração",
  atendente: "Recepção",
  profissional: "Profissional de saúde",
  paciente: "Paciente",
  acompanhante: "Acompanhante",
};

// Menu de cada perfil: [seção, [rota...]]
const MENUS = {
  administrador: [
    ["Atendimento", ["painel", "filas", "atendimentos", "pacientes"]],
    ["Estrutura", ["leitos", "recursos", "equipe"]],
    ["Clínico", ["receitas"]],
    ["Gestão", ["simulacao", "relatorios", "notificacoes", "auditoria", "configuracoes"]],
  ],
  atendente: [
    ["Atendimento", ["painel", "filas", "atendimentos", "pacientes"]],
    ["Estrutura", ["leitos", "recursos", "equipe"]],
    ["Gestão", ["relatorios", "notificacoes"]],
  ],
  profissional: [
    ["Atendimento", ["painel", "filas", "atendimentos", "pacientes"]],
    ["Estrutura", ["leitos", "recursos", "equipe"]],
    ["Clínico", ["receitas"]],
    ["Gestão", ["relatorios", "notificacoes"]],
  ],
  paciente: [[null, ["minha-area"]]],
  acompanhante: [[null, ["minha-area"]]],
};

const INTERVALO_ATUALIZACAO_MS = 15000;
let temporizador = null;

// ---------------------------------------------------------------- Entrada

// Ordem e título dos grupos na tela "Entrar como"
const GRUPOS_ENTRADA = [
  ["administrador", "Administração"],
  ["atendente", "Recepção"],
  ["profissional", "Profissionais de saúde"],
  ["paciente", "Pacientes"],
  ["acompanhante", "Acompanhantes"],
];
let pessoasEntrada = [];

async function mostrarLogin() {
  pararAtualizacao();
  fecharDialogo();
  document.getElementById("app").hidden = true;
  document.getElementById("tela-login").hidden = false;
  document.getElementById("login-erro").hidden = true;
  const busca = document.getElementById("login-busca");
  busca.value = "";
  try {
    const [hospital, pessoas] = await Promise.all([api.get("/hospital"), api.get("/entrar")]);
    aplicarHospital(hospital);
    pessoasEntrada = pessoas;
  } catch (e) {
    pessoasEntrada = [];
    mostrarErroEntrada(`Não foi possível carregar a lista de pessoas: ${e.message}`);
  }
  desenharPerfis();
}

function mostrarErroEntrada(texto) {
  const erro = document.getElementById("login-erro");
  erro.textContent = texto;
  erro.hidden = false;
}

function desenharPerfis() {
  const termo = document.getElementById("login-busca").value.trim().toLocaleLowerCase("pt-BR");
  const visiveis = pessoasEntrada.filter((p) => !termo || p.nome.toLocaleLowerCase("pt-BR").includes(termo));
  const grupos = GRUPOS_ENTRADA
    .map(([tipo, titulo]) => [titulo, visiveis.filter((p) => p.tipo === tipo)])
    .filter(([, pessoas]) => pessoas.length > 0)
    .map(([titulo, pessoas]) => h("section.perfis__grupo",
      h("h3", titulo),
      h("div.perfis__lista", pessoas.map((p) => h("button.perfil", { type: "button", onclick: () => entrar(p.id) },
        h("strong", p.nome), h("span", p.detalhe))))));
  limpar(document.getElementById("lista-perfis"),
    grupos.length > 0 ? grupos : h("p.texto-suave", termo ? "Ninguém com esse nome." : "Nenhuma pessoa cadastrada."));
}

async function entrar(usuarioId) {
  document.getElementById("login-erro").hidden = true;
  try {
    estado.usuario = await api.entrar(usuarioId);
    iniciarApp();
  } catch (e) {
    mostrarErroEntrada(e.message);
  }
}

function aplicarHospital(hospital) {
  if (!hospital) return;
  estado.hospital = hospital;
  document.title = `${hospital.nome} · Gestão de atendimento`;
  document.querySelectorAll("[data-hospital-nome]").forEach((el) => { el.textContent = hospital.nome; });
  document.querySelectorAll("[data-hospital-endereco]").forEach((el) => { el.textContent = hospital.endereco; });
}

async function sair() {
  await api.sair();
  estado.usuario = null;
  location.hash = "";
  mostrarLogin();
}

// ---------------------------------------------------------------- Aplicação

function iniciarApp() {
  document.getElementById("tela-login").hidden = true;
  document.getElementById("app").hidden = false;
  document.getElementById("usuario-nome").textContent = estado.usuario.nome;
  document.getElementById("usuario-papel").textContent = PAPEIS[estado.usuario.tipo] ?? "";
  montarMenu();

  const rota = rotaDoEndereco();
  if (!rotaPermitida(rota)) {
    location.hash = `#/${rotaInicial()}`;
  } else {
    navegar();
  }
}

function rotaInicial() {
  return MENUS[estado.usuario.tipo][0][1][0];
}

function rotaPermitida(rota) {
  return MENUS[estado.usuario.tipo].some(([, rotas]) => rotas.includes(rota));
}

function rotaDoEndereco() {
  return location.hash.replace(/^#\/?/, "") || "";
}

function montarMenu() {
  const menu = document.getElementById("menu");
  limpar(menu, MENUS[estado.usuario.tipo].map(([secao, rotas]) => [
    secao && h("li.menu__secao", { role: "presentation" }, secao),
    rotas.map((rota) => h("li",
      h("button.menu__item", { type: "button", dataset: { rota }, onclick: () => { location.hash = `#/${rota}`; } },
        icone(TELAS[rota].icone), TELAS[rota].titulo))),
  ]));
}

async function navegar() {
  if (!estado.usuario) return;
  const rota = rotaDoEndereco();
  if (!rotaPermitida(rota)) {
    location.hash = `#/${rotaInicial()}`;
    return;
  }
  estado.rota = rota;
  document.getElementById("app").classList.remove("app--menu-aberto");
  document.querySelectorAll(".menu__item").forEach((b) => {
    if (b.dataset.rota === rota) b.setAttribute("aria-current", "page");
    else b.removeAttribute("aria-current");
  });
  if (dialogoAberto()) fecharDialogo();
  await desenhar();
  document.getElementById("conteudo").focus({ preventScroll: true });
  agendarAtualizacao();
}

/** Redesenha a tela atual (usado depois de cada ação) */
export async function desenhar() {
  const tela = TELAS[estado.rota];
  if (!tela) return;
  const titulo = document.getElementById("titulo-pagina");
  const subtitulo = document.getElementById("subtitulo-pagina");
  const acoes = document.getElementById("acoes-pagina");
  const conteudo = document.getElementById("conteudo");
  try {
    const resultado = await tela.desenhar();
    titulo.textContent = resultado.titulo ?? tela.titulo;
    subtitulo.textContent = resultado.subtitulo ?? "";
    limpar(acoes, resultado.acoes ?? []);
    limpar(conteudo, resultado.conteudo);
  } catch (e) {
    titulo.textContent = tela.titulo;
    limpar(conteudo, h("p.formulario__erro", e.message));
  }
}
estado.redesenhar = desenhar;

function agendarAtualizacao() {
  pararAtualizacao();
  if (!TELAS[estado.rota]?.atualizaSozinha) return;
  temporizador = setInterval(() => {
    // Não atrapalha quem está preenchendo um formulário
    if (!dialogoAberto() && document.visibilityState === "visible") desenhar();
  }, INTERVALO_ATUALIZACAO_MS);
}

function pararAtualizacao() {
  if (temporizador) clearInterval(temporizador);
  temporizador = null;
}

// ---------------------------------------------------------------- Partida

document.getElementById("botao-sair").addEventListener("click", sair);
document.getElementById("login-busca").addEventListener("input", desenharPerfis);
document.getElementById("botao-menu").addEventListener("click", () => {
  document.getElementById("app").classList.toggle("app--menu-aberto");
});
window.addEventListener("hashchange", navegar);
quandoSessaoExpirar(() => {
  estado.usuario = null;
  avisar("Sua sessão expirou. Entre novamente.", "erro");
  mostrarLogin();
});

(async function iniciar() {
  if (temSessao()) {
    try {
      estado.usuario = await api.get("/sessao");
      aplicarHospital(await api.get("/hospital"));
      iniciarApp();
      return;
    } catch { /* sessão antiga: volta para a entrada */ }
  }
  mostrarLogin();
})();
