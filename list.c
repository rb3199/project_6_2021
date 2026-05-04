#include "udpchat.h"
/*
Author: Rojan Banmali (rb3199)
This module consists of functions related to client list
Client object are and stored as linked list.

*/

//Client Head Pointer
static client_t *client_hp;

/*Init dummy client*/
void client_list_init(void)
{
	//memset(&client_end,0,sizeof(client_top));
	//strcpy(&client_top.name,"Server");
	client_hp=NULL;
	return;
}

/*
client_add:
add client to list
*/

int client_list_add(client_t *cp)
{

	client_t *new_cp;

	for(new_cp=client_hp; new_cp!=NULL; new_cp=new_cp->next) {

		if(strcmp(new_cp->name,cp->name)==0) {
			console_write(1,"[Client found. Updating client ip.]\n");
			break;
		}
	}

	if(new_cp==NULL) {
		new_cp = (client_t *)malloc(sizeof(client_t));
		if(new_cp==NULL) {
			pexit("Error creating new client",1);
		}
#if udpchat_debug
		printf("Client head pointer %p\n",(void*)client_hp);
#endif
		new_cp->next=client_hp;
		client_hp=new_cp;
	}

	//Copy client passed in parameter into new_cp
	memcpy(new_cp,cp,(sizeof(struct sockaddr_in)+CLIENT_NAME_CHAR_MAX*sizeof(char)));
	new_cp->online=cp->online;
#if udpchat_debug
	console_write(0,"Client added to list...\n");
#endif
	return 0;
}

/*
delete client by name:
delete client from list
*/

int client_list_delete(char *name)
{
	client_t *cp;
	client_t *cp_last;

	for(cp=client_hp; cp!=NULL; cp=cp->next) {

		if(strcmp(cp->name, name)==0) break;
		cp_last=cp;
	}

	if(cp!=NULL) {

		if(cp == client_hp) { //if the match is the fisrt node.
			client_hp = cp->next;

		} else {

			cp_last->next=cp->next;
		}
		free(cp);
	}

	return 0;
}


/*Client set offline


*/
int client_list_set_offine(char *name)
{

	client_t *cp;

	cp=client_list_lookup(name);
	if (cp==NULL) return 0;
	cp->online=0;
	return 1;
}

/*Client set online


*/
int client_list_set_onine(char *name)
{
	client_t *cp;
	cp=client_list_lookup(name);
	if (cp==NULL) return 0;
	cp->online=1;
	return 1;
}


/*
client_lookup:
lookup client in list
*/

client_t *client_list_lookup(char *name)
{

	client_t *cp=NULL;

	for(cp=client_hp; cp!=NULL; cp=cp->next) {
		if(strcmp(cp->name, name)==0) break;
	}
	return cp;
}
/*
client_free:
free client list
*/

void client_list_free(void)
{
	client_t *next;

	for(; client_hp!=NULL; client_hp=next) {
		next=client_hp->next;
#if udpchat_debug
		console_write(0,"freeing clients..\n");
#endif // udpchat_debug
		free(client_hp);
	}

	return;
}

/*
client_list_print:
print client list
*/

void client_list_print(void)
{

	client_t *cp;

#if udpchat_debug
	console_write(0,"Printing online client list..\n");
#endif // udpchat_debug

	int i=0;
	console_write(0,"\n");
	console_write(0,"   name     ip          port   online \n");
	console_write(0,"--------------------------------------\n");
	for(cp=client_hp; cp!=NULL; cp=cp->next) {
		if (cp!=NULL) {
			console_write(0,"%d) %s %s      %d   %d\n",
			       i++,
			       cp->name,
			       inet_ntoa(cp->sockaddr.sin_addr),
			       ntohs(cp->sockaddr.sin_port),
			       cp->online);

		}
	}
	console_write(1,"");
	return;
}

//Fill client list
//TODO: Check len/*p for overflow
int client_list_get(char*p)
{

	client_t *cp;

	char n=0;
	int len=sizeof(char);
	//first slot is for num client
	for(cp=client_hp; cp!=NULL; cp=cp->next) {
		if (cp!=NULL) {
			strcpy(&p[len],cp->name);
			len+= strlen(cp->name)+1;
			memcpy(&p[len],(char*)&cp->sockaddr,sizeof(struct sockaddr_in));
			len+=sizeof(struct sockaddr_in);
			memcpy(&p[len],(char*)&cp->online,sizeof(cp->online));
			len+=sizeof(cp->online);
			++n;
		}
	}
	p[0]=n;
	return len;
}

/*
get client head pointer


*/
client_t *client_list_get_hp()
{
	return client_hp;
}
/*
lookup:
lookup client by name


client_t *lookup(char *name)
{
	client_t *cp;

	for(cp=client_hp; cp!=NULL; cp=cp->next) {

		if(strcmp(name,cp->name)==0) {
			return cp;
		}
	}
	return NULL;
}

*/

