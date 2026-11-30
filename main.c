#include "functions.h"


// MAIN 
int main(int argc, char *argv[]) {
    User user;
    clear_user(&user);
    user.peerport = 0;
    
    char buffer[MAXSIZE];                               // guarda linha escrita no terminal (pelo user)
    char command[MAXSIZE];                              // tipo de pedido

    //auxiliar porque só depois de validar é que copiamos para user
    char uid_aux[MAXSIZE];
    char password_aux[MAXSIZE];
    
    char dsip[MAXSIZE] = "tejo.tecnico.ulisboa.pt";     // argumento default proque os argumentos sao opcionais
    char dsport[MAXSIZE] = "59000";
    char ds_command[MAXSIZE];                           // mensagem enviada para o DS
    char response[MAXSIZE];                             // resposta recebida do DS

    char filename[MAXSIZE];
    char label[MAXSIZE];

    struct addrinfo hints;                              // informações sobre o tipo de socket que queremos criar
    struct addrinfo *res;                               // o que o getaddrinfo vai devolver, que contem a informação do DS
    struct addrinfo hints_tcp;
    struct addrinfo *res_tcp;
    int fd, errcode, Fsize = 0;
    
    char peer_ip[16];                                   // informações do peer para comunicação tcp
    int peer_tcpport;
    char peer_uid[UID_SIZE + 1];

    signal(SIGPIPE, SIG_IGN);                           // casos como write num socket que fecha a meio
    signal(SIGINT, handle_sigint);
    signal(SIGCHLD, SIG_IGN);
    
    if(argc != 3 && argc != 5 && argc != 7) {
        printf("Usage: %s -m peerport [-n DSIP] [-p DSport]\n", argv[0]);
        exit(1);
    }
    if (strcmp(argv[1], "-m") != 0) {
        printf("missing -m option\n");
        exit(1);
    }
    for (int i = 0; argv[2][i] != '\0'; i++) {          // verifica se peerport é número antes de utilizar atoi
        if(!isdigit(argv[2][i])) {
            printf("Invalid peerport\n");
            exit(1);
        }
    }
    int peerport = atoi(argv[2]);                       //converter string para int
    if (!valid_peerport(peerport)) {
        printf("invalid peerport\n");
        exit(1);
    }


    if(argc >= 5) {                                     // existe pelo menos uma opção -n ou -p
        if ((strcmp(argv[3],"-n")) == 0)  {                         
            strcpy(dsip, argv[4]);
        } else if ((strcmp(argv[3], "-p")) == 0){
           strcpy(dsport, argv[4]); 
        } else {
            printf("Invalid input\n");
            exit(1);
        }
        if (argc == 7) {                                // existe as duas opcoes -n e -p
            if(strcmp(argv[3], "-n") == 0 && strcmp(argv[5], "-p") == 0) {
                strcpy(dsport, argv[6]);
            } else {
            printf("Invalid input\n");
            exit(1);
            }
        }
    }
    
        user.peerport = peerport; 

        fd = socket(AF_INET, SOCK_DGRAM, 0);            // cria socket UDP
        if (fd == -1) exit(1);
        
        // udp
        memset(&hints, 0, sizeof(hints));
        hints.ai_family = AF_INET;                      // endereços IPv4
        hints.ai_socktype = SOCK_DGRAM;                 // UDP

        errcode = getaddrinfo(dsip, dsport, &hints, &res);
        if (errcode != 0) exit(1);
           
        // tcp
        memset(&hints_tcp, 0, sizeof(hints_tcp));
        hints_tcp.ai_family = AF_INET;                  // endereços IPv4
        hints_tcp.ai_socktype = SOCK_STREAM;            // TCP

        errcode = getaddrinfo(dsip, dsport, &hints_tcp, &res_tcp);      
        if (errcode != 0) exit(1);

        // TIMEOUT 5s (quando o servidor não é o DS)
        struct timeval timeout;
        timeout.tv_sec = 5;
        timeout.tv_usec = 0;

        // aplicar esse timeout à receção no socket UDP
        if (setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) == -1) {
            perror("setsockopt");
            close(fd);
            exit(1);
        }
        
        // socket tcp que fica à escuta de ligações de outros users
        int fd_peer;
        fd_peer = socket(AF_INET, SOCK_STREAM, 0);      // cria socket tcp para comunicação com o peer
        if (fd_peer == -1) {    
            perror("socket");
            exit(1);
        }

        struct addrinfo hints_peer, *res_peer;
        char peerport_str[6];

        sprintf(peerport_str, "%d", peerport);
        memset(&hints_peer, 0, sizeof(hints_peer));

        hints_peer.ai_family = AF_INET;                 // endereços IPv4
        hints_peer.ai_socktype = SOCK_STREAM;           // TCP 
        hints_peer.ai_flags = AI_PASSIVE;               

        errcode = getaddrinfo(NULL, peerport_str, &hints_peer, &res_peer);

        if (errcode != 0) {
            fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(errcode));
            close(fd_peer);
            exit(1);
        }

        // associa o socket ao porto local para quando chegarem ligações, utilizarem este socket
        if (bind(fd_peer, res_peer->ai_addr, res_peer->ai_addrlen) == -1) {
            perror("bind");
            freeaddrinfo(res_peer);
            close(fd_peer);
            exit(1);
        }

        freeaddrinfo(res_peer);

        if (listen(fd_peer, 5) == -1) {                 // a aplicação fica à espera de ligações no porto indicado
            perror("listen");                           // 5 é o número de ligações que aceitamos em espera do accept  
            close(fd_peer);
            exit(1);
        }

        fd_set inputs, testfds;                         // inputs é a lista de fds que o select fica a vigiar
        FD_ZERO(&inputs);                               // começa o conjunto de inputs vazio
        FD_SET(STDIN_FILENO, &inputs);                  // terminal para ler comandos escritos pelo user
        FD_SET(fd_peer, &inputs);                       // novas conexões de peers

        int max_fd;                                     // maior descriptor para o select saber até onde procurar descriptors
        if (fd_peer > STDIN_FILENO) { 
            max_fd = fd_peer;
        } else {
            max_fd = STDIN_FILENO;
        }

        // COMANDOS
        while(1) {

            testfds = inputs;                           // copiar os descriptors para testfds que queremos monitorizar (select altera)
            
            // SO diz ao select para verificar descritores de 0 a max_fd incluído
            int n = select(max_fd + 1, &testfds, NULL, NULL, NULL); 
            if (n == -1) {                              // n indica quantos descriptors ficaram  prontos
                if (errno == EINTR) {                   // verifica se o select falhou por signal
                    if (ctrl_c) {
                        ctrl_c = 0;

                        if (user.logged_in) {
                            convert_ds("logout", &user, ds_command, filename, Fsize, label, peer_uid);

                            if (ds_communication(fd, ds_command, response, res)) {
                                ds_reply(response, &user, peer_ip, &peer_tcpport);
                            }
                        }
                    }
                    break;                              // caso o erro seja de signal ctrlC manda pedido de logout e acaba o programa
                }
                perror("select");
                break;
            }
            if (FD_ISSET(STDIN_FILENO, &testfds)) {                 // FD_ISSET diz se o fd foi marcado pronto pelo select
                if(fgets(buffer, MAXSIZE, stdin) == NULL) {         // lê a linha escrita no terminal
                    break;
                }
                if(sscanf(buffer, "%s", command)!= 1) continue;     // retiramos a primeira palavra (comando ex. login)
                
                // LOGIN
                if (strcmp(command, "login") == 0) {
                    int n = sscanf(buffer, "%*s %s %s", uid_aux, password_aux);
                    if (n != 2) {
                        printf("Incorrect arguments\n");
                        continue;
                    }
                    if(user.logged_in) {                            // se já existe alguém logged in, não permitimos outro login
                        printf("Please logout first\n");
                        continue;
                    }
            
                    if(valid_input(uid_aux, password_aux)) {        // verifica o input
                        
                        strcpy(user.uid, uid_aux);
                        strcpy(user.password, password_aux);

                        convert_ds(command, &user, ds_command, filename, Fsize, label, peer_uid);   // converte dados do user numa mensagem para DS
                        if (ds_communication(fd, ds_command, response, res)) {                      // envia a mensagem para o DS e recebe resposta
                            ds_reply(response, &user, peer_ip, &peer_tcpport);                      // interpreta a resposta do DS
                        }
                    } else {
                        printf("Incorrect arguments\n");
                    }
                    
                // LOGOUT
                } else if (strcmp(command, "logout") == 0) {
                    if (!user.logged_in) {                          // só faz log out se estiver alguem logged in
                        printf("Please login first\n");
                        continue;
                    }
                    
                    // conversão, comunicação UDP, resposta
                    convert_ds(command, &user, ds_command, filename, Fsize, label, peer_uid);                      
                    if (ds_communication(fd, ds_command, response, res)) {
                        ds_reply(response, &user, peer_ip, &peer_tcpport);
                    } 
                    
                // UNREGISTER
                }  else if (strcmp(command, "unregister") == 0) {
                    if (!user.logged_in) {                          // só faz unregister se estiver alguem logged in
                        printf("Please login first\n");
                        continue;
                    }
                    
                    // conversão, comunicação UDP, resposta
                    convert_ds(command, &user, ds_command, filename, Fsize, label, peer_uid);                   
                    if (ds_communication(fd, ds_command, response, res)) {
                        ds_reply(response, &user, peer_ip, &peer_tcpport);
                    }
                    
                // EXIT
                } else if (strcmp(command, "exit") == 0) {
                    if(user.logged_in) { printf("Please logout first\n");} 
                    else { break; }                                  // acaba o programa         


    // PHASE 2
                // PUBLISH 
                } else if(strcmp(command, "publish") == 0) {
                    if (!user.logged_in) {
                        printf("please login first\n");
                        continue;
                    }

                    // ignoramos a primeira palavra e lemos o filename e label
                    int n = sscanf(buffer, "%*s %s %s", filename, label);  
                    if (n != 2) {
                        printf("Incorrect arguments\n");
                        continue;
                    }
                    Fsize = open_file(filename);                     // tenta abrir o ficheiro e obter o tamanho
                    if (Fsize == -1) {
                        printf ("File does not exist\n");
                        continue;
                    }

                    // valida as informações do publish (filename, tamanho do ficheiro e label)
                    if (!valid_publish(filename, Fsize, label)) {
                        printf("Invalid file\n");
                        continue;
                    }

                    // conversão, comunicação UDP, resposta
                    convert_ds(command, &user, ds_command, filename, Fsize, label, peer_uid);   // comunicação com o DS 
                    if (ds_communication(fd, ds_command, response, res)) {
                        ds_reply(response, &user, peer_ip, &peer_tcpport);
                    } 

                // REMOVE 
                } else if (strcmp(command, "remove") == 0) {
                    if (!user.logged_in) {
                        printf("Please login first\n");
                        continue;
                    }
                    int n = sscanf(buffer, "%*s %s", filename);
                    if (n != 1) {
                        printf("Incorrect arguments\n");
                        continue;
                    }
                    if (!valid_filename(filename)) {                 // valida o filename
                        printf("Incorrect arguments\n");
                        continue;
                    }

                    // conversão, comunicação UDP, resposta
                    convert_ds(command, &user, ds_command, filename, Fsize, label, peer_uid);   // comunicação com o DS 
                    if (ds_communication(fd, ds_command, response, res)) {
                        ds_reply(response, &user, peer_ip, &peer_tcpport);
                    }
                
                // LIST
                } else if (strcmp(command, "list") == 0) {
                    // conversão, comunicação UDP, resposta
                    convert_ds(command, &user, ds_command, filename, Fsize, label, peer_uid);   // comunicação com o DS 
                    if (ds_communication(fd, ds_command, response, res)) {
                        ds_reply(response, &user, peer_ip, &peer_tcpport);
                    }

                // VERSIONS - TCP
                } else if(strcmp(command, "versions") == 0) {

                    int n = sscanf(buffer, "%*s %s", filename); 
                    if (n != 1) {
                        printf("Incorrect arguments\n");
                        continue;
                    }
                    if (!valid_filename(filename)) {                 // valida filename
                        printf("Invalid file\n");
                        continue;
                    }

                    char *versions_response = malloc(VERSIONS_MAXSIZE);
                    if (versions_response == NULL) {
                        perror("malloc");
                        continue;
                    }
                    // conversão, comunicação TCP, resposta
                    convert_ds(command, &user, ds_command, filename, Fsize, label, peer_uid);   // comunicação com o DS 
                    if (ds_tcp_communication(ds_command, versions_response, res_tcp, VERSIONS_MAXSIZE)) {
                        ds_reply(versions_response, &user, peer_ip, &peer_tcpport);
                    } 
                    free(versions_response);

                // GET
                } else if(strcmp(command, "get") == 0) {
                    if (!user.logged_in) { 
                        printf("Please login first\n");
                        continue;
                    }
                    int n = sscanf(buffer, "%*s %s", filename); 
                    if (n != 1) {
                        printf("Incorrect arguments\n");
                        continue;
                    }
                    if (!valid_filename(filename)) {
                        printf("Invalid file\n");
                        continue;
                    }

                    char *versions_response = malloc(VERSIONS_MAXSIZE);
                    if (versions_response == NULL) {
                        perror("malloc");
                        continue;
                    }
                    
                    // obtem o versions do ficheiro pedido internamente
                    convert_ds("versions", &user, ds_command, filename, Fsize, label, peer_uid);    // pedir versions ao DS
                    if (!ds_tcp_communication(ds_command, versions_response, res_tcp, VERSIONS_MAXSIZE)) {
                        printf("error communicating to ds\n");
                        free(versions_response);
                        continue;
                    }

                    // seleciona o peer mais recente
                    if (!select_peer(versions_response, peer_uid, &user)) {      // escolher o peer com a primeira versão disponível do ficheiro
                        printf("No available peer found\n");
                        free(versions_response);
                        continue;
                    }
                    free(versions_response);

                    convert_ds("where", &user, ds_command, filename, Fsize, label, peer_uid);       // construir a mensagem do where para o DS
                    if (!ds_communication(fd, ds_command, response, res)) {                         // enviar WHR ao DS por udp
                        printf("error communicating to ds\n");
                        continue;
                    }

                    //inicializar aqui em vez de ser no ds reply caso dê erro e a funcao nao entre ai, e depois o peer ta com valores antigos pq nao entrou no ds reply
                    peer_ip[0] = '\0'; 
                    peer_tcpport = 0;

                    ds_reply(response, &user, peer_ip, &peer_tcpport);                              // interpretar a resposta do DS e obter o IP e porta TCP do peer
                    if (peer_ip[0] == '\0' || peer_tcpport == 0) {
                        continue;
                    }


                    int fd_get = connect_peer(peer_ip, peer_tcpport);                               // estabelecer ligação TCP com o peer
                    if (fd_get == -1) {
                        printf("error connecting to peer\n");
                        continue;
                    }

                    if (!send_get(fd_get, filename)) {                                              // enviar o pedido GET para o peer
                        printf("invalid GET request\n");
                        close(fd_get);
                        continue;
                    }

                    if (!receive_file(fd_get, filename)) {
                        close(fd_get);
                        continue;
                    }   
                    close(fd_get); 

                // comando nao reconhecido
                } else {
                    printf("Unknown command\n");
                } 
            }
            // fd_peer mantem se aberto, fd client fecha assim que termina a conversa
            if (FD_ISSET(fd_peer, &testfds)){                           // o select marcou fd_peer como pronto
                int fd_client = accept(fd_peer, NULL, NULL);            // atende a ligação e devolve o descritor para o peer
                if (fd_client == -1) {
                    perror("accept");
                    continue;
                }
                pid_t pid = fork();

                if (pid == -1) {
                    perror("fork");
                    close(fd_client);
                    continue;
                }

                // PROCESSO FILHO
                if (pid == 0) {
                    signal(SIGINT, SIG_IGN);
                    close(fd_peer);
                    close(fd);
                    set_timeout(fd_client, 5);
                    peer_request(fd_client);
                    close(fd_client);
                    _exit(0);
                }

                // PROCESSO PRINCIPAL
                close(fd_client);                                
            }
        
        }
    
    freeaddrinfo(res);
    freeaddrinfo(res_tcp);
    close(fd);
    close(fd_peer); 
    return 0;
    
}

// SELECT diz ao programa que pode aceitar comandos do fd do teclado e do fd do socket ao mesmo tempo, sem nao dava ao mesmo tempo

//./user -m 58001 -n 193.136.138.142 -p 59000
// ./user -m peerport [-n DSIP] [-p DSport]

//login 675846 abcdef12
//login 676767 abcdef12


//melhorias ainda por ver:
//sscanf(buffer, "%*s %24s %20s", filename, label);   para o sscanf nao dar overflow
// ver se é preciso limitar "logout lixo" com "extra"