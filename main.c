#include "udpchat.h"
/*
Author: Rojan Banmali (rb3199)
updchat is a udp socket based chat application
which demostrates simple application level protocol
that provide reliable message delivery between clients.

*/

static const char error_usage_msg[]="Server Mode: $ udpchat -s ServerPort.\n"
                                    "Client Mode: $ udpchat -c ClientName ServerIP ServerPort ClientPort\n"
                                    "ClientName: Max 32 characters\n"
                                    "ServerIP: aaa.bbb.ccc.ddd\n"
                                    "ServerPort: 1024-65535\n"
                                    "ClientPort: 1024-65535";


const char prompt_str[]=">>> ";

char tx_buf[SOCKET_BUF_SIZE];
char rx_buf[SOCKET_BUF_SIZE];
char keybuf[KEY_CHAR_MAX];
static pthread_mutex_t printf_mutex;

int main(int argc, char *argv[])
{
	char client_name[CLIENT_NAME_CHAR_MAX];
	int server_port, client_port;
	char server_ip_addr[16];

	if (argc<3) pexit(error_usage_msg,0); //few arguments

	client_list_init();
	pthread_mutex_init(&printf_mutex,NULL);

//Check server  mode
	if(strcmp(argv[1],"-s")==0) {

		if(argc>3)pexit(error_usage_msg,0);

//Check server port
		server_port = atoi(argv[2]);

		if(server_port<PORT_MIN||server_port>PORT_MAX)
			pexit("Error: Invalid port number",0);

//!ENTER SERVER MODE. server.c
		return server_main(server_port);

//Check client mode
	} else if(strcmp(argv[1],"-c")==0) {
		if(argc!=6) pexit(error_usage_msg,0);//few arguments

//get and check server client port
		server_port = atoi(argv[4]);
		client_port = atoi(argv[5]);

		if(server_port<PORT_MIN||server_port>PORT_MAX
		   ||client_port<PORT_MIN||client_port>PORT_MAX)

			pexit("Error: Invalid port number",0);


		//get and check client name
		int slen=strlen(argv[2]);
		if(slen>CLIENT_NAME_CHAR_MAX-1) //1 extra character occupies '\0'
			pexit("Error: Client name too long",0);

		strcpy(client_name,argv[2]);

		//get and check ip address bytes
		size_t len = strlen(argv[3]);
		if(len<7||len>15) pexit("Error:Invalid Server IP address",0);

		char *ipch_ptr=strtok(argv[3],".");
		while( ipch_ptr!= NULL ) {
			int sip=atoi(ipch_ptr);
			if (sip<0||sip>254)
				pexit("Error: Invalid server IP address",0);
			ipch_ptr = strtok(NULL, ".");
		}

		strcpy(server_ip_addr,argv[3]);

//! ENTER CLIENT MODE. client.c
		return client_main(client_name,
		                   inet_addr(server_ip_addr),
		                   server_port,
		                   client_port
		                  );
		//Argument error
	} else {
		pexit(error_usage_msg,0);
	}

	//error if main gets here

	return 1;
}


/*
Print and Exit
free dynamically created clients
if any

*/
void pexit(const char*str, int err)
{

	client_list_free();//free dynamically allocated client list

	if(err==1) {
		perror(str);
	} else {
		printf("%s\n",str);
	}

	exit(0);
}

/*
console write

this is async thread safe function
that writes to screen and prints prompt
if prompt=1 after outputting the texts.

*/

void console_write(int prompt,const char*fmt,...)
{
	va_list args;

	pthread_mutex_lock(&printf_mutex);

	va_start(args,fmt);
	vprintf(fmt,args);
	if (prompt) {
		write(STDIN_FILENO,prompt_str,sizeof(prompt_str));
	}

	pthread_mutex_unlock(&printf_mutex);
    return;
}
/*
print array

Used for debugging

*/

void print_array(char*p, int len)
{
	int i;

	for(i=0; i<len; i++) {
		printf("%d: %d : %c\n",i, p[i], p[i]);
	}
	return;
}
