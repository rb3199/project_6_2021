#include "udpchat.h"
/*
Author: Rojan Banmali (rb3199)
This module is for Server MODE
Thread server_main handles inputs from the keyboard.

Thread th_server_reciever is server state machine that also handles
messages to and from socket.

User commands are passed as events from server_main
to th_server_reciever thread

*/

static int socket_id;
static struct sockaddr_in client_addr;
static pthread_t tid;
static pthread_mutex_t th_event_mutex;
static th_arg_t th_arg;

static FILE *filep;
static char client_name[CLIENT_NAME_CHAR_MAX];
static char file_name[CLIENT_NAME_CHAR_MAX+5]; //extra chars for ".txt"
static char file_line[FILE_MAX_LINE];

static time_t rawtime;
static struct tm* timeinfo;

static server_sm_t server_sm; //Server State Machine
static void *th_server_reciever(void*arg);
static int server_client_add(char*name, struct sockaddr_in *cla);

//static char recv_buffer[RECV_BUF_SIZE];
//static int recv_len;
//static char new_client_name[CLIENT_NAME_CHAR_MAX];

//!Server Handle user keyboard input
//!
//!
//!
int server_main(int sp)
{
	th_arg_t *pta = &th_arg;
	TH_EVENT_HANDLED(pta);
	socket_id = sock_init(sp);

	char rclient_name[CLIENT_NAME_CHAR_MAX];//client name
	char tcmd[10];//terminal command

	int ret = pthread_create(&tid, NULL, th_server_reciever,(void*) pta);

	if (ret) {
		close(socket_id);
		pexit("Error creating thread",1);
	}

	console_write(1,"");

//!Handle for user input
//!CTRL-D will quit the loop
	while (fgets(keybuf, sizeof(keybuf), stdin) != NULL) {
		//  int slen;
		char *token;
		token=strtok(keybuf," ");
		strncpy(tcmd,token,sizeof(tcmd)); //get first word
		//slen=strlen(tcmd)+1;//track buffer

		//check if the first word is a command

		if((tcmd[strlen(tcmd)-1]=='\n')) {
			tcmd[strlen(tcmd)-1]='\0';
			//print client list
			if(strcmp(tcmd,"list")==0) {
				client_list_print();
			} else if(strcmp(tcmd,"reg")==0) {

			}
		} else if ((strcmp(tcmd,"ping")==0)) {
			//check for second argument(client name)
			token=strtok(NULL," ");
			if(token!=NULL) {
				strncpy(rclient_name,token,sizeof(rclient_name));
				//client name needs to be atleast a letter
				if(*token!='\n') {
					char*np= strchr(rclient_name,'\n');
					if(np!=NULL) *np ='\0';
					if(server_client_ping(rclient_name,
					                      CLIENT_PING_TIMEOUT,
					                      PING_RETRY_COUNT)
					  ) {
						console_write(1,"[Ping successful]\n");
					} else {
						console_write(1,"[Ping fail]\n");
					}

				}
			}
		}

		//printf("%s",prompt_str);
	}

//! Quit Server
	console_write(1,"Quit command recieved..\n");

	pthread_mutex_lock(&th_event_mutex);
	TH_EVENT_POST_EXIT(pta);
	pthread_mutex_unlock(&th_event_mutex);

	client_list_free();

	pthread_join(tid,NULL); // Wait for thread to terminate.
	close(socket_id);
	return 0;
}


//!Server State Machine thread
//!
//!
//!
static void *th_server_reciever(void*arg)
{

	command_t cmd_rx, cmd_tx;
	int wlen, clen;
	ssize_t rlen;
	th_arg_t *me = (th_arg_t *)arg;

	server_sm = STATE_SERVER_IDLE;

	while(server_sm!=STATE_SERVER_DONE) {
//!Handle event posted by threads outside
		th_event_t evt=th_event_get(me,&th_event_mutex);
		if(evt!=TH_NO_EVENT) {
			if(evt==TH_EXIT) server_sm = STATE_SERVER_TERMINATE;
		}
		th_event_clear(me,&th_event_mutex);

//!Server State Machine
		switch(server_sm) {

//!STATE: Server Idle state waiting for socket data
		case(STATE_SERVER_IDLE):
			//get data from socket;
			rlen = sock_get_data(&socket_id,
			                     &rx_buf,
			                     sizeof(rx_buf),
			                     &client_addr);

			if(rlen>0) {

				memcpy((char*)&cmd_rx,rx_buf,sizeof(command_t));

				strncpy(client_name,
				        &rx_buf[sizeof(command_t)],
				        CLIENT_NAME_CHAR_MAX);

				strncpy(file_name,
				        client_name,
				        CLIENT_NAME_CHAR_MAX);

				strcat(file_name,".txt");

//!STATE: Register clients
				if(cmd_rx==CMD_CLIENT_REG) {
                    client_t *cp = client_list_lookup(client_name);
//!Client name already exist. Send reg fail.
                    if(cp!=NULL &&
                   (cp->sockaddr.sin_port!=client_addr.sin_port||
                    strcmp(inet_ntoa(cp->sockaddr.sin_addr),
                            inet_ntoa(client_addr.sin_addr))!=0)){

						cmd_tx=CMD_CLIENT_REG_FAIL;
						memcpy(tx_buf,&cmd_tx,sizeof(cmd_tx));
						sendto(socket_id,
						tx_buf,
						sizeof(tx_buf),
						MSG_CONFIRM,
						(struct sockaddr*)&client_addr,
						sizeof(struct sockaddr_in));

                    break;
                    }
					server_client_add(client_name,
					                  &client_addr);
					server_sm = STATE_SERVER_SEND_LIST;
//!Send offline message for incoming client
					filep = fopen(file_name,"r");
					if(filep==NULL) break;// file doesn't exist
					cmd_tx=CMD_SERVER_SEND_OFFLINE_MSG;
					memcpy(file_line,&cmd_tx,sizeof(cmd_tx));
					clen=sizeof (client_addr);
					while(fgets(&file_line[sizeof(cmd_tx)],
					            sizeof(file_line),filep)!=NULL) {
#ifdef udpchat_debug
						printf("sending offline messages...\n");
#endif

//!!put offline messages in socket buffer
						sendto(socket_id,file_line,
						       sizeof(file_line),
						       MSG_CONFIRM,
						       (struct sockaddr*)&client_addr,
						       sizeof(struct sockaddr_in));
					}
//!! Delete stored messages after sending.
					fclose(filep);
					remove(file_name);

//!STATE: Deregister clients
				} else if(cmd_rx==CMD_CLIENT_DREG) {

//Send dereg ACK
					cmd_tx=CMD_CLIENT_DREG_ACK;
					memcpy(rx_buf,&cmd_tx,sizeof(cmd_tx));
					sendto(socket_id,
					       rx_buf,
					       sizeof(rx_buf),
					       MSG_CONFIRM,
					       (struct sockaddr*)&client_addr,
					       sizeof(struct sockaddr_in));

					//client_list_delete(client_name);
					client_list_set_offine(client_name);
					server_sm = STATE_SERVER_SEND_LIST;

//!Store offline messages
				} else if(cmd_rx==CMD_CLIENT_MSG
				          ||cmd_rx==CMD_CLIENT_OFFLINE_MSG) {
					console_write(1,"[Recieved offline message.]\n");
//!Check if client is actually online
					if(server_client_ping(client_name,
					                      CLIENT_PING_TIMEOUT,
					                      PING_RETRY_COUNT)
					  ) {
						console_write(1,"[Client is online.Resending client list.]");
						server_sm = STATE_SERVER_SEND_LIST;
//!Open file to store incoming message
					}
					filep = fopen(file_name,"a+");
					if(filep==NULL)pexit("Error storing offline message",1);
					//add header in the txt file if it doesnot exist
					fgets(file_line,sizeof(file_line),filep);
//!Put header on top of the file
					if(strcmp(file_line,"[You have messages]\n")!=0) {
						fputs("[You have messages]\n",filep);
					}
					char *pmsg=&rx_buf[sizeof(command_t)+ sizeof(client_name)];
					time(&rawtime);
					timeinfo=localtime(&rawtime);
					fputs(pmsg,filep);
					char*nl=strchr(pmsg+sizeof(client_name),'\n');//eliminate new line
					if(nl!=NULL) *nl='>';
					fputs(pmsg+sizeof(client_name),filep);
					fputs(asctime(timeinfo),filep);
					fclose(filep);
//!!Send offile messages ACK
					cmd_tx = CMD_CLIENT_OFFLINE_MSG_ACK;
					sendto(socket_id,&cmd_tx,
					       sizeof(cmd_tx),
					       MSG_CONFIRM,
					       (struct sockaddr*)&client_addr,
					       sizeof(struct sockaddr_in));
					//printf("deleting: %s\n",client_name);
					//client_list_delete(client_name); //remote client from list
					if(cmd_rx!=CMD_CLIENT_OFFLINE_MSG) {
						client_list_set_offine(client_name);
						server_sm=STATE_SERVER_SEND_LIST;
					}
				}
			}

			break;

//!STATE:Send updated list to clients
//!data format is: |command|+num of clients|+client_t1|+client...|
		case(STATE_SERVER_SEND_LIST):
            client_list_print();
			wlen=0;
			cmd_tx=CMD_CLIENT_LIST_BROADCAST;
			memcpy(tx_buf,(char*)&cmd_tx,sizeof(cmd_tx));
			wlen=sizeof(cmd_tx);
			//get client list
			wlen+=client_list_get(&tx_buf[wlen]);
			clen=sizeof (client_addr);
			client_t *cp;
			//iteratively send updated list to all clients in list
			for(cp=client_list_get_hp(); cp!=NULL; cp=cp->next) {
				sendto(socket_id,tx_buf,wlen,
				       MSG_CONFIRM,(struct sockaddr*)&cp->sockaddr,
				       clen);
			}

#ifdef udpchat_debug
			printf("Broadcasting client list...\n");
			printf("%s",prompt_str);
#endif
			server_sm = STATE_SERVER_IDLE;
			break;

		case(STATE_SERVER_TERMINATE):
			console_write(1,"Terminating Server..\n");

			server_sm=STATE_SERVER_DONE;

			break;

		default:

			break;

		}
	}

	pthread_exit(NULL);

}


/*
add new client to client list

*/

int server_client_add(char*name, struct sockaddr_in *cla)
{

#ifdef udpchat_debug
	printf("Client add request recieved...\n");
#endif
	client_t nc;
	memset(&nc,0,sizeof(nc));
	nc.online=1;
	memcpy(&nc.sockaddr,cla,sizeof(struct sockaddr_in));
	strcpy(nc.name, name);
	client_list_add(&nc);
	//check messages in offline file;

	return 0;
}

/*
server to client ping
check cmd and name to verify

*/
int server_client_ping(char*name, int timeout_ms,int retry)
{

	client_t *cp;
	struct sockaddr_in rx_client_addr;

	command_t cmd = CMD_CLIENT_PING;
	int mlen = sizeof(cmd)+CLIENT_NAME_CHAR_MAX;

	cp = client_list_lookup(name); //loopup client in list


	if (cp==NULL) {
		console_write(1,"[Ping couldn't find %s]\n",name);
		return 0;
	}

	char* rxb = malloc(mlen);
	if (rxb == NULL) pexit("Error allocating memory for ping...\n",1);
	char* txb = malloc(mlen);
	if (txb == NULL) {
		free(rxb);
		pexit("Error allocating memory for ping...\n",1);
	}

	memcpy(txb,&cmd,sizeof(cmd));
	strncpy(&txb[sizeof(cmd)],
	        name,
	        CLIENT_NAME_CHAR_MAX);

	sendto(socket_id,
	       txb,
	       mlen,
	       MSG_CONFIRM,
	       (struct sockaddr*)&cp->sockaddr,
	       sizeof (client_addr));
	tmr_stop();
	int count = retry;
#ifdef udpchat_debug
	printf("Pinging %s...\n",name);
#endif
	while(count) {

		int rlen = sock_get_data(&socket_id,
		                         rxb,
		                         mlen,
		                         &rx_client_addr);
		if(rlen > 0) {
			memcpy(&cmd,rxb,sizeof(cmd));
			if(cmd==CMD_CLIENT_PING
			   && strcmp(&rxb[sizeof(cmd)],name)==0) {
				//response recieved
				console_write(1,"[Recieved ping from %s.]\n",name);
				tmr_stop();
				free(rxb);
				free(txb);
				return 1;
			}

		}

		if(th_tmr_is_timeout()) {
			console_write(1,"pinging %s...\n",name);
			sendto(socket_id,
			       txb,
			       mlen,
			       MSG_CONFIRM,
			       (struct sockaddr*)&cp->sockaddr,
			       sizeof (client_addr));
			tmr_start(timeout_ms);
			count--;
		}
	}

	free(rxb);
	free(txb);
	return 0;
}
