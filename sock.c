#include "udpchat.h"
/*
Author: Rojan Banmali (rb3199)
This module consists of socket related functions
common to clinet.c and server.c

*/

/*
sock_init:
Initialize socket
*/

int sock_init(int p)
{
struct sockaddr_in socket_addr;
int sid;

	socket_addr.sin_family = AF_INET;
	socket_addr.sin_port = htons(p);
	socket_addr.sin_addr.s_addr = INADDR_ANY;

//Create TCP Socket
	sid = socket(AF_INET,SOCK_DGRAM,0);
	if(sid < 0) pexit("Error sevrer socket",1);
//Bind Socket
	int ret = bind(sid,(struct sockaddr*)&socket_addr, sizeof(socket_addr));
	if (ret==-1) pexit("Error server binding",1);

return sid;
}

/*
sock_get_data:
Recieve data from socket recieve buffer.
Non Blocking function.
*/

ssize_t sock_get_data(int*psid,void*p, int sz, struct sockaddr_in *cla)
{
    ssize_t dlen = 0;
	fd_set socket_set;
	struct timeval socket_set_timeout;
	FD_ZERO(&socket_set);
	FD_SET(*psid,&socket_set);
	socket_set_timeout.tv_sec = 0;
	socket_set_timeout.tv_usec = SOCKET_TIMEOUT_US;

	int sid = (*psid);
	int sret= select(sid+1,&socket_set,NULL,NULL,&socket_set_timeout);

	if(sret==0) {}; //do something;

	if(FD_ISSET (sid, &socket_set)) {

		socklen_t len;
		len = sizeof(struct sockaddr);
		//Recieve data from client
		dlen = recvfrom(sid, p, sz,
		             MSG_WAITALL, ( struct sockaddr *) cla,
		             &len);

		if(dlen>1) {
#ifdef udpchat_debug
			//printf("data recieved in socket..\n");
#endif
		}

	} else {
		//printf("read timeout\n");
	}

	return dlen;
}
