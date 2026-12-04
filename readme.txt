NetBoX – Redes de Computadores 2026/2027

Grupo: 22
Turno: L07
Elementos: Leonor Silvestre 114603, Rita Chung 114627


COMPILAÇÃO

Para compilar o projeto, executar o seguinte comando: make


EXECUÇÃO

    ./user -m peerport [-n DSIP] [-p DSport]

- peerport – Porto TCP local (obrigatório).
- DSIP – Endereço do Directory Server (opcional).
- DSport – Porto do Directory Server (opcional).

Quando omitidos, são utilizados os seguintes valores:

- DSIP: tejo.tecnico.ulisboa.pt
- DSport: 59000


COMANDOS DISPONÍVEIS

- login UID password – Iniciar sessão ou registar um utilizador.
- logout – Terminar sessão.
- unregister – Eliminar o registo do utilizador.
- publish filename label – Publicar um ficheiro.
- remove filename – Remover a publicação de um ficheiro.
- list – Listar os ficheiros publicados.
- versions filename – Consultar as versões de um ficheiro.
- get filename – Descarregar um ficheiro de outro peer.
- exit – Terminar a aplicação.

O comando where é utilizado internamente durante a execução do comando get.

Os ficheiros descarregados são guardados na diretoria de execução da aplicação.


ORGANIZAÇÃO DOS FICHEIROS

- main.c – Inicialização da aplicação, interpretação dos comandos e gestão dos sockets através de select().
- functions.c – Implementação das funções de validação, comunicação com o DS e transferência de ficheiros entre peers.
- functions.h – Declaração das funções, estruturas e constantes utilizadas.
- Makefile – Compilação do projeto.
- readme.txt – Documentação do projeto.


ROBUSTEZ

A aplicação inclui validação dos argumentos e comandos introduzidos pelo utilizador, tratamento de erros nas chamadas 
de sistema e nas mensagens do protocolo, assim como timeouts para evitar bloqueios indefinidos. Foram também implementados 
ciclos de leitura e escrita para lidar com transferências parciais de dados em TCP, verificações do estado de autenticação do utilizador 
e o fecho adequado dos sockets e ficheiros utilizados, de modo a evitar que a aplicação termine inesperadamente em situações de erro.