#include "udpchat.h"

/*
Author: Rojan Banmali (rb3199)
This module is for CLIENT MODE
Thread client_main handles inputs from the keyboard.

Thread th_client_reciever is client state machine that also handles
messages to and from socket.

User commands are passed as events from client_main
to th_client_reciever thread

*/

//! My Name (client)*
static char my_name[CLIENT_NAME_CHAR_MAX];

static int socket_id;
static int sock_read_en;
static struct sockaddr_in server_addr;
struct sockaddr_in client_addr;

static pthread_t tid;
static th_arg_t th_arg;
static pthread_mutex_t th_event_mutex;
static pthread_mutex_t th_msg_mutex;
static pthread_attr_t tattr;

static void *th_client_reciever(void*arg);
static void client_dreg();
static void client_th_post_msg(client_t*cp,
                               command_t cmd,
                               char*pdata,
                               int len,
                               th_arg_t* ptarg,
                               pthread_mutex_t *mutex);

void client_th_free_msg(th_arg_t* ptarg,
                        pthread_mutex_t *mutex);

void client_send_ack(char*cname);

///!Client Main
/*
Handle user commands

*/
///

int client_main(char*cn, in_addr_t ip, int sp, int cp)
{

	char rclient_name[CLIENT_NAME_CHAR_MAX];//recieving client
	char tcmd[10];//terminal command

	strcpy(my_name,cn);

//!Initialize local client list
	client_list_init();
	//Server Address
	server_addr.sin_family = AF_INET;
	server_addr.sin_port = htons(sp);
	server_addr.sin_addr.s_addr = ip;

//!Initialize socket
	socket_id=sock_init(cp);

//!Create thread to handle incoming data
	th_arg_t *ptarg = &th_arg;
	th_arg_init(ptarg);
	//by default threads are joinable so NULL can be pass instead of tattr.
	int ret = pthread_attr_init(&tattr);
	ret = pthread_attr_setdetachstate(&tattr,PTHREAD_CREATE_JOINABLE);
	ret = pthread_create(&tid, NULL, th_client_reciever, (void *)ptarg);

	if (ret) {
		close(socket_id);
		pexit("Error creating thread",1);
	}
//!Handle user input from the terminal
//!CTRL-D will quit the loop
	while (fgets(keybuf, sizeof(keybuf), stdin) != NULL) {

		char *token;
		int slen=0;
		token=strtok(keybuf," ");
		strncpy(tcmd,token,sizeof(tcmd)); //get first word
		slen=strlen(tcmd)+1;//track buffer
		//check if the first word is a command

		if((tcmd[strlen(tcmd)-1]=='\n')) {
			tcmd[strlen(tcmd)-1]='\0';

			//dereg command
			if(strcmp(tcmd,"dereg")==0) {
#ifdef udpchat_debug
				console_write(0,"Dereg request recieved...\n");
#endif
				th_event_post(ptarg,TH_CLIENT_DREG,&th_event_mutex);

			} else if(strcmp(tcmd,"reg")==0) {
#ifdef udpchat_debug
				console_write(0,"Reg request recieved...\n");
#endif
				th_event_post(ptarg,TH_CLIENT_REG,&th_event_mutex);
			} else if(strcmp(tcmd,"list")==0) {
				client_list_print();
			}

//!Send message command
		} else if ((strcmp(tcmd,"send")==0)) {
			//check for second argument(client name)
			token=strtok(NULL," ");
			if(token!=NULL) {
				strncpy(rclient_name,token,sizeof(rclient_name));
				slen+=strlen(rclient_name)+1;//track buffer
				//client name needs to be atleast a letter
				if(*token!='\n') {
					//check for client
					client_t *cp = client_list_lookup(rclient_name);
					//make sure client is valid and sm is not in process of sending messages
					if(cp!=NULL && (!ptarg->lock)) {
						if(strcmp(cp->name,my_name)!=0) {
							//Handle long messages
							char* pmsg = &keybuf[slen];
							while(strchr(pmsg,'\n')==NULL) {
								//this loop is for extremely long messages that are over
								//keybuf size.Needs thread event buffer to work.
								//TODO: test it with event buffer
								int mlen=strlen(pmsg)+1;
								client_th_post_msg(cp,
								                   CMD_CLIENT_MSG,
								                   pmsg,
								                   mlen,
								                   ptarg,
								                   &th_msg_mutex);
								pmsg = keybuf;
								fgets(pmsg, sizeof(keybuf), stdin);

							}
							//normal messages or last of extremely long message
							if(strchr(pmsg,'\n')!=NULL) {
								int mlen=strlen(pmsg)+1;
								client_th_post_msg(cp,
								                   CMD_CLIENT_MSG,
								                   pmsg,
								                   mlen,
								                   ptarg,
								                   &th_msg_mutex);

							}
						}

					}
				}
			}
		}
	}

//!Clean up and quit program
	console_write(1,"Quit command recieved..\n");
	pthread_attr_destroy(&tattr);

	th_event_post(ptarg,TH_EXIT,&th_event_mutex);
	pthread_join(tid,NULL);
	close(socket_id);
	return 0;
}


//!Client thread to handle incoming messages
/*
Client thread state machine



*/


static void *th_client_reciever(void*arg)
{
	static client_sm_t client_sm; //Client State Machin

	th_arg_t *me = (th_arg_t *)arg;
	command_t cmd_tx, cmd_rx;
	ssize_t rlen;

	tmr_stop();
	int dtry_count=0;
	int terminate=0;
	//Client State Machine
	client_sm = STATE_CLIENT_REG; //Entry point

	th_event_clear(me,&th_event_mutex);

	while(client_sm!=STATE_CLIENT_DONE) {

//!Handle thread events posted from client_main
		th_event_t evt=th_event_get(me,&th_event_mutex);
		if(evt!=TH_NO_EVENT) {
			if(evt==TH_CLIENT_REG) client_sm=STATE_CLIENT_REG;
			if(evt==TH_CLIENT_DREG) client_sm=STATE_CLIENT_DREG;
			if(evt==TH_CLIENT_SEND_MSG) client_sm=STATE_CLIENT_SEND_MSG;
			if(evt==TH_CLIENT_WAIT_MSG_ACK) client_sm=STATE_CLIENT_WAIT_MSG_ACK;
			if((evt==TH_EXIT) && (client_sm==STATE_CLIENT_SLEEP)) {
				client_sm=STATE_CLIENT_DONE;
			} else if(evt==TH_EXIT) {
				client_sm=STATE_CLIENT_TERMINATE;
			}
			th_event_clear(me,&th_event_mutex);
		}


//!Get Data from socket only if sock_read_en = 1. NON BLOCKING CALL.
		if(sock_read_en) {
			rlen=sock_get_data(
			         &socket_id,
			         rx_buf,
			         sizeof(rx_buf),
			         &client_addr);
			sock_read_en=0;

		}

//!CLIENT STATE MACHINE
		switch (client_sm) {

//!State: Register client
		case(STATE_CLIENT_REG):
			cmd_tx = CMD_CLIENT_REG;
			memcpy(tx_buf,(char*)&cmd_tx,sizeof(cmd_tx));
			int len=sizeof(cmd_tx);
			strcpy(&tx_buf[len],my_name);
			len+=strlen(my_name)+1; //extra byte for '\0'
			//TODO: check len
			sendto(socket_id,&tx_buf,len,
			       MSG_CONFIRM,(struct sockaddr*)&server_addr,
			       sizeof(server_addr));
#ifdef udpchat_debug
			console_write(1,"Requesting server to add me...\n");
#endif
			client_sm = STATE_CLIENT_IDLE;

			break;

//!State: Deregister client
		case(STATE_CLIENT_DREG):
			client_dreg();
			if(dtry_count >= DREG_RETRY_COUNT) {
				console_write(1,"[Failed to deregister.]\n");
				pexit("[Exiting..]\n",0);
				//client_sm=STATE_CLIENT_SUSPEND;
				break;
			} // initialize ack counter
			sock_read_en=1;
			client_sm=STATE_CLIENT_WAIT_DREG_ACK;

			break;

//!State: Wait for deregistration ACK
		case (STATE_CLIENT_WAIT_DREG_ACK):

			if (rlen>0) {
				memcpy((char*)&cmd_rx,rx_buf,sizeof(command_t));
				char right_sender=~strcmp(
				                      &rx_buf[sizeof(command_t)],
				                      my_name);

				if(cmd_rx==CMD_CLIENT_DREG_ACK
				   && right_sender) {
					console_write(1,"[Deregistration successful]\n");
					client_t *cp = client_list_lookup(my_name);
					cp->online=0;
					//CHANGE THIS STATE
					dtry_count = 0;
					if(terminate) {
						client_sm=STATE_CLIENT_DONE;
					} else {
                        client_list_free();
						client_sm=STATE_CLIENT_SLEEP;

					}

					break;
				}
			}

			while(th_tmr_is_timeout()) {
				console_write(1,"Requesting server to deregister...\n");
				client_sm=STATE_CLIENT_DREG;
				dtry_count++;
				sock_read_en=1;
				tmr_start(CLIENT_DREG_TIMEOUT);
			}

			break;

//!State: Send message to client
		case(STATE_CLIENT_SEND_MSG):
			sock_read_en=1; //read socket enable
			//if client is offline send to server
			if(me->cp->online == 0) {
				cmd_tx = CMD_CLIENT_OFFLINE_MSG; //Send offline messages directly to server
				memcpy(me->vp,&cmd_tx,sizeof(cmd_tx));
				sendto(socket_id,
				       me->vp,
				       me->len,
				       MSG_CONFIRM,
				       (struct sockaddr*)&server_addr,
				       sizeof(struct sockaddr_in));
				console_write(0,"[Message sent to server.]\n");
				client_sm=STATE_CLIENT_IDLE;
				break;
			}
			//if client is online send to client
			sendto(socket_id,
			       me->vp,
			       me->len,
			       MSG_CONFIRM,
			       (struct sockaddr*)&me->cp->sockaddr,
			       sizeof(struct sockaddr_in));
			tmr_stop();
			client_sm=STATE_CLIENT_WAIT_MSG_ACK;

			break;

//!State: Wait for client message ACK
		case(STATE_CLIENT_WAIT_MSG_ACK):

			if (rlen>0) {
				memcpy((char*)&cmd_rx,rx_buf,sizeof(command_t));

				char right_sender=strcmp(
				                      &rx_buf[sizeof(command_t)],
				                      me->cp->name);

				if(cmd_rx == CMD_CLIENT_MSG_ACK
				   && right_sender) {

//!Ack recieved from expected Sender
					console_write(1,"[Message recieved by %s]\n",me->cp->name);
					tmr_stop();
					sock_read_en=1;
					client_sm=STATE_CLIENT_IDLE;
					/*set lock until allocated memory from client main
					is FREE to be able to resend message*/
//!FREE MEMORY ALLOCATED DURING MSG SEND
					client_th_free_msg(me,&th_msg_mutex);
#ifdef udpchat_debug
					console_write(1,"Freeing memory allocated for msg...\n");
#endif

					break;
				}
			}
//!Wait for timeout upon NO ACK
			if(th_tmr_is_timeout() && me->counter) {
				console_write(0,"trying...\n");
				client_sm=STATE_CLIENT_START_TMR;
				me->counter--;
			} else if(me->counter < 1) {
//!Send message to server.
				client_sm=STATE_CLIENT_IDLE;
				console_write(0,"[No ACK from %s, message sent to server.]\n",me->cp->name);
				sendto(socket_id,
				       me->vp,
				       me->len,
				       MSG_CONFIRM,
				       (struct sockaddr*)&server_addr,
				       sizeof(struct sockaddr_in));
				client_sm=STATE_CLIENT_IDLE;

//!FREEING MEMORY ALLOCATED DURING MSG SEND
				client_th_free_msg(me,&th_msg_mutex);
#ifdef udpchat_debug
				console_write(1,"Freeing memory allocated for msg...\n");
#endif
			}

			break;

//!State: Start message timer
		case (STATE_CLIENT_START_TMR):
			tmr_start(CLIENT_MSG_TIMEOUT);
			//Resend message
			client_sm=STATE_CLIENT_SEND_MSG;

			break;

//!State: Wait for data
		case(STATE_CLIENT_IDLE):
			sock_read_en=1;
			if (rlen>0) {
#ifdef udpchat_debug
				console_write(1,"Parsing incoming messages...");
#endif
				len=0;
				client_t cp;
				char numcl;
				memcpy((char*)&cmd_rx,rx_buf,sizeof(command_t));

//!Update client table
				if(cmd_rx==CMD_CLIENT_LIST_BROADCAST) {
#ifdef udpchat_debug
					console_write(1,"[Updating client list]...");
#endif
					len+=sizeof(command_t);
					numcl=rx_buf[len++];
//!Destroy client list and rebuild
					client_list_free();
					int i;

					for(i=0; i<numcl; i++) {
						strcpy(cp.name, &rx_buf[len]);
						len+=strlen(&rx_buf[len])+1;    //+1 for '\0'
						memcpy((char*)&cp.sockaddr,&rx_buf[len],
						       sizeof(cp.sockaddr));
						len+=sizeof(cp.sockaddr);
						memcpy(&cp.online,&rx_buf[len],sizeof(cp.online));
						len+=sizeof(cp.online);
						client_list_add(&cp);
					}
//!Print client list and rebuild
					console_write(0,"\n");
					console_write(0,"[Client list updated]\n");
					console_write(0,"[Total clients: %d]\n",numcl);
					client_list_print();
					client_t * cp=client_list_lookup(my_name);
					if(cp!=NULL) {
						if (cp->online==1) {
							console_write(1,"[Welcome you are registered]\n");
						}
					}


				} else if(cmd_rx==CMD_CLIENT_MSG) {

//!Print message from client
					char *sender= &rx_buf[sizeof(command_t)
					                      +sizeof(cp.name)];

					console_write(1,"%s %s",sender,
					              &rx_buf[sizeof(command_t)
					                      +sizeof(my_name)
					                      +sizeof(cp.name)]);


//!Send Ack to client
					client_send_ack(sender);

//!Print Offline messages
				} else if(cmd_rx==CMD_SERVER_SEND_OFFLINE_MSG) {
					console_write(0,"%s",&rx_buf[sizeof(command_t)]);

//!Reply to ping from server
				} else if(cmd_rx==CMD_CLIENT_PING) {
#ifdef udpchat_debug
					printf("Replying to ping...\n");
#endif
					sendto(socket_id,
					       rx_buf,
					       (sizeof(cmd_rx)+sizeof(my_name)),
					       MSG_CONFIRM,
					       (struct sockaddr*)&client_addr,
					       sizeof(struct sockaddr_in));

				} else if(cmd_rx==CMD_CLIENT_OFFLINE_MSG_ACK) {
					console_write(1,"[Messages recieved by server and saved]\n");
//!FREEING MEMORY ALLOCATED DURING MSG SEND

					client_th_free_msg(me,&th_msg_mutex);
				}else if(cmd_rx==CMD_CLIENT_REG_FAIL){
                    console_write(1,"[client_name already exist. Choose a different name.]\n");
                    pexit("",0);
				}

				if(cmd_rx==CMD_CLIENT_MSG_ACK) {
#ifdef udpchat_debug
					console_write(1,"Unkown ACK recieved\n");
#endif
				}

			}

			break;

//!State: Client suspended.
		case(STATE_CLIENT_SLEEP):

			break;

//!State: Terminate program

		case(STATE_CLIENT_TERMINATE):

			console_write(1,"Terminating Client..\n");
			terminate=1;
			client_sm=STATE_CLIENT_DREG;

			break;

//!State do nothing
		case(STATE_CLIENT_DONE):
			console_write(1,"...\n");

			break;

//!State default
		default:

			break;

		}

	}

	th_event_clear(me,&th_event_mutex);
	client_list_free();
	pthread_exit(0);

}



/*
client dereg
call from state machine

*/

void client_dreg()
{
	char *pdata=malloc(CLIENT_NAME_CHAR_MAX+sizeof(command_t)+1);
	if(pdata==NULL) pexit("Client dreg malloc error",1);

	command_t cmd = CMD_CLIENT_DREG;
	memcpy(pdata,(char*)&cmd,sizeof(cmd));
	int len=sizeof(cmd);
	strcpy(&pdata[len],my_name);
	len+=strlen(my_name)+1; //extra byte for '\0'
	sendto(socket_id,pdata,len,
	       MSG_CONFIRM,(struct sockaddr*)&server_addr,
	       sizeof(server_addr));
#ifdef udpchat_debug
	printf("Deregistering from server...\n");
#endif

	free(pdata);
	return;
}

/*
client create and post msg.
call from client_main

MEMORY NEEDS TO GET FREED OUTSIDE OF THIS CALL!!

msg format: command + client_name + my_name + txt_message

*/
void client_th_post_msg(client_t*cp,
                        command_t cmd,
                        char*pdata,
                        int len,
                        th_arg_t* ptarg,
                        pthread_mutex_t *mutex)
{
	int nlen=sizeof(command_t)+sizeof(my_name)+sizeof(cp->name)+2*sizeof(char)+len;// 2 extra chars for": "
	int tlen=0; //memory index
	char *pm=malloc(nlen);
	if(pm==NULL) pexit("Error client_msg_sent_malloc",1);

	pthread_mutex_lock(mutex);

	tlen=sizeof(command_t);
	memcpy(pm,&cmd,tlen);//add command to message

	memcpy(&pm[tlen],cp->name,sizeof(cp->name));//add client name to msg
	tlen+=sizeof(cp->name);

	memcpy(&pm[tlen],my_name,sizeof(my_name));//add my name to msg
	tlen+=sizeof(my_name);
	pm[tlen++]=':';
	pm[tlen++]=' ';
	memcpy(&pm[tlen],pdata,len); //add text data
	ptarg->vp=pm;
	ptarg->len=nlen;//len+tlen; //total of message length
	ptarg->event = TH_CLIENT_SEND_MSG;
	ptarg->cp=cp;
	ptarg->counter=5;
	ptarg->lock=1;

	pthread_mutex_unlock(mutex);

#ifdef udpchat_debug
	printf("Allocating memory for msg...\n");
#endif

	return;
}

/*
free client msg after message to client
created by client_th_post_msg has been sent

*/
void client_th_free_msg(th_arg_t* ptarg,
                        pthread_mutex_t *mutex)
{
	pthread_mutex_lock(mutex);
	if(ptarg->lock) {
		ptarg->lock=0;
		ptarg->counter=0;
		free(ptarg->vp);
	}
	pthread_mutex_unlock(mutex);
	return;
}

/*
Send client ack
call from state machine

*/
void client_send_ack(char*cname)
{

	client_t *cp = client_list_lookup(cname);

	if(cp==NULL) {
		printf("Client for ACK not found...\n");
		return;
	}

	char *pm=malloc(sizeof(command_t)+sizeof(CLIENT_NAME_CHAR_MAX));

	if(pm==NULL) pexit("Error client_send_ack malloc",1);

	command_t cmd = CMD_CLIENT_MSG_ACK;
	memcpy(pm,&cmd, sizeof(command_t));

	int len = sizeof(command_t);

	memcpy(&pm[len],cname,strlen(cname));
	len+=strlen(cname);

	sendto(socket_id,
	       pm,
	       len,
	       MSG_CONFIRM,
	       (struct sockaddr*)&cp->sockaddr,
	       sizeof(struct sockaddr_in));
	free(pm);
	return;
}
