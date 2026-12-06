#ifndef PROCESSADORLOTE_H
#define PROCESSADORLOTE_H

#include <istream>
#include <string>
#include <vector>

class Paciente;
class Atendimento;
class FilaAtendimento;

class ProcessadorLote {
private:
    std::string m_arquivoEntrada;
    std::vector<Paciente*> m_pacientesImportados;
    std::vector<Atendimento*> m_atendimentosImportados;

    bool importarDeStream(std::istream& fluxo);

public:
    explicit ProcessadorLote(const std::string& arquivoEntrada = "");
    ~ProcessadorLote();

    void setArquivoEntrada(const std::string& caminho);
    std::string getArquivoEntrada() const;

    bool importarDados();
    bool importarDeTexto(const std::string& conteudoCsv);
    int processarPacientes(FilaAtendimento* fila);

    void limparDados();
    void liberarPosse();

    const std::vector<Paciente*>& getPacientesImportados() const;
    const std::vector<Atendimento*>& getAtendimentosImportados() const;
    int getQuantidadeImportada() const;
};

#endif // PROCESSADORLOTE_H