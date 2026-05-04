#ifndef UDPCHAT_H_INCLUDED
#define UDPCHAT_H_INCLUDED

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <pthread.h>
#include <sys/select.h>
#include <malloc.h>
#include <time.h>

#define PORT_MAX 65535
#define PORT_MIN 1024

#define CLIENT_NAME_CHAR_MAX 32
#define CLIENT_MSG_TIMEOUT 200
#define CLIENT_DREG_TIMEOUT 500
#define CLIENT_PING_TIMEOUT 200
#define KEY_CHAR_MAX 1024
#define DREG_RETRY_COUNT 5
#define PING_RETRY_COUNT 3

#define FILE_MAX_LINE 1024
#define SOCKET_BUF_SIZE 2048

#define SOCKET_TIMEOUT_US 100000

//#define udpchat_debug 0 //Enable this for debug trace

#define TH_EVENT_HANDLED(x) x->event=TH_NO_EVENT
#define TH_EVENT_POST_EXIT(x) x->event=TH_EXIT


//client state mahine states
typedef enum {STATE_CLIENT_DONE=0,
              STATE_CLIENT_REG,
              STATE_CLIENT_DREG,
              STATE_CLIENT_WAIT_DREG_ACK,
              STATE_CLIENT_IDLE,
              STATE_CLIENT_SEND_MSG,
              STATE_CLIENT_START_TMR,
              STATE_CLIENT_WAIT_MSG_ACK,
              STATE_CLIENT_HANDLE_MSG,
              STATE_CLIENT_SLEEP,
              STATE_CLIENT_TERMINATE
             } client_sm_t;

//server state machine states
typedef enum {STATE_SERVER_DONE=0,
              STATE_SERVER_IDLE,
              STATE_SERVER_SEND_LIST,
              STATE_SERVER_ADD_WAIT,
              STATE_SERVER_HANDLE_MSG,
              STATE_SERVER_TERMINATE
             } server_sm_t;

//socket message commands
typedef enum {CMD_CLIENT_NOTHING=0,
              CMD_CLIENT_REG,
              CMD_CLIENT_REG_FAIL,
              CMD_CLIENT_DREG,
              CMD_CLIENT_DREG_ACK,
              CMD_CLIENT_LIST_BROADCAST,
              CMD_CLIENT_MSG,
              CMD_CLIENT_MSG_ACK,
              CMD_SERVER_SEND_OFFLINE_MSG,
              CMD_CLIENT_OFFLINE_MSG,
              CMD_CLIENT_OFFLINE_MSG_ACK,
              CMD_CLIENT_PING
             } command_t;

//thread events
typedef enum {TH_NO_EVENT=0,
              TH_CLIENT_REG,
              TH_CLIENT_DREG,
              TH_CLIENT_SEND_MSG,
              TH_CLIENT_WAIT_MSG_ACK,
              TH_EXIT
             } th_event_t;


//client type
typedef struct client_stt client_t;

struct client_stt {
	char name[CLIENT_NAME_CHAR_MAX];
	struct sockaddr_in sockaddr;
	int online;
	client_t *next;
};

//thread argument type
typedef struct {
	th_event_t event;
	client_t *cp;
	void *vp;
	int len;
	int counter;
	int lock;
} th_arg_t;

//timer type
typedef struct {
	int msec;
	int timeout;
} th_tmr_arg_t;

//!Function Prototypes
/*server.c*/
int server_main(int sp);
int server_client_ping(char*name, int timeout_ms, int retry);

/*client.c*/
int client_main(char*cn, in_addr_t ip, int sp, int cp);

/*main.c*/
void pexit(const char*str, int err);
void th_event_post(void*arg,th_event_t evt, pthread_mutex_t *mutex);
void th_event_clear(void*arg, pthread_mutex_t *mutex);
th_event_t th_event_get(void*arg,pthread_mutex_t *mutex);
void th_arg_init(void*arg);
void print_array(char*p, int len);
void console_write(int prompt,const char*fmt,...);

/*sock.c*/
ssize_t sock_get_data(int*psid, void*p, int sz, struct sockaddr_in *cla);
int sock_init();

/*list.c*/
void client_list_init(void);
int client_list_add(client_t *cp);
int client_list_delete(char *name);
void client_list_free(void);
void client_list_print(void);
int client_list_get(char*p);
client_t *client_list_get_hp();
client_t *client_list_lookup(char *name);
int client_list_set_offine(char *name);
int client_list_set_onine(char *name);

/*tmr.c*/
void tmr_start(int msec);
void tmr_stop(void);
int th_tmr_is_timeout(void);
int th_tmr_is_timeout(void);
void tmr_init(void);

//Global vars
extern const char prompt_str[];
extern int errno;
extern char tx_buf[SOCKET_BUF_SIZE];
extern char rx_buf[SOCKET_BUF_SIZE];
extern char keybuf[KEY_CHAR_MAX];

#endif // UDPCHAT_H_INCLUDED
