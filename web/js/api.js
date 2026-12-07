// Comunicação com o servidor C++ (rotas /api/...)

const CHAVE_SESSAO = "hospital-sessao";

function lerToken() {
  try { return sessionStorage.getItem(CHAVE_SESSAO); } catch { return null; }
}

function salvarToken(token) {
  try {
    if (token) sessionStorage.setItem(CHAVE_SESSAO, token);
    else sessionStorage.removeItem(CHAVE_SESSAO);
  } catch { /* navegação privada: a sessão vale só enquanto a aba estiver aberta */ }
}

let tokenAtual = lerToken();
let aoExpirar = () => {};

export class ErroApi extends Error {
  constructor(mensagem, status) {
    super(mensagem);
    this.status = status;
  }
}

export function quandoSessaoExpirar(funcao) {
  aoExpirar = funcao;
}

export function temSessao() {
  return Boolean(tokenAtual);
}

async function requisitar(metodo, caminho, corpo) {
  const opcoes = { method: metodo, headers: {} };
  if (tokenAtual) opcoes.headers["X-Sessao"] = tokenAtual;
  if (corpo !== undefined) {
    opcoes.headers["Content-Type"] = "application/json";
    opcoes.body = JSON.stringify(corpo);
  }

  let resposta;
  try {
    resposta = await fetch(`/api${caminho}`, opcoes);
  } catch {
    throw new ErroApi("Sem conexão com o servidor. Verifique se o programa ainda está rodando.", 0);
  }

  let dados = null;
  try { dados = await resposta.json(); } catch { /* resposta sem corpo JSON */ }

  // 401 com sessão aberta = sessão expirou; sem sessão é só login errado
  if (resposta.status === 401 && tokenAtual) {
    tokenAtual = null;
    salvarToken(null);
    aoExpirar();
  }
  if (!resposta.ok) {
    throw new ErroApi(dados?.erro ?? `Erro ${resposta.status}`, resposta.status);
  }
  return dados;
}

export const api = {
  get: (caminho) => requisitar("GET", caminho),
  post: (caminho, corpo = {}) => requisitar("POST", caminho, corpo),
  put: (caminho, corpo = {}) => requisitar("PUT", caminho, corpo),
  del: (caminho) => requisitar("DELETE", caminho),

  async entrar(usuarioId) {
    const dados = await requisitar("POST", "/sessao", { usuarioId });
    tokenAtual = dados.token;
    salvarToken(tokenAtual);
    return dados.usuario;
  },

  async sair() {
    try { await requisitar("DELETE", "/sessao"); } catch { /* já expirada */ }
    tokenAtual = null;
    salvarToken(null);
  },
};
