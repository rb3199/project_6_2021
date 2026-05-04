#include "udpchat.h"
/*
Author: Rojan Banmali (rb3199)
This module consists thread and timer related functions

*/

static pthread_t tmr_tid;
static pthread_attr_t tattr;

pthread_mutex_t tmr_mutex;
th_tmr_arg_t th_tmr_arg;

void *th_tmr_sleep(void *arg);

void tmr_init(void){
    th_tmr_arg.timeout=0;
    return;
}
void tmr_start(int msec)
{

th_tmr_arg.msec=msec;

	th_tmr_arg.timeout=0;
	int ret = pthread_attr_init(&tattr);
	ret = pthread_attr_setdetachstate(&tattr,PTHREAD_CREATE_DETACHED);
	ret=pthread_create(&tmr_tid,
	                       NULL,
	                       th_tmr_sleep,
	                       (void*) &th_tmr_arg);

    pthread_attr_destroy(&tattr);
	if (ret) pexit("Error creating timer thread",1);

}

void tmr_stop(void)
{
	pthread_mutex_lock(&tmr_mutex);
	th_tmr_arg.timeout=1;
	pthread_mutex_unlock(&tmr_mutex);
	return;
}

void *th_tmr_sleep(void *arg)
{

	th_tmr_arg_t *ptarg = (th_tmr_arg_t *)arg;

	int msec = ptarg->msec;

	int tnow = clock()*1000/CLOCKS_PER_SEC;
	int tend= tnow+msec;

	do {
		tnow=clock()*1000/CLOCKS_PER_SEC;
	} while(tnow<=tend && th_tmr_arg.timeout<1);
	th_tmr_arg.timeout=1;
	pthread_exit(0);

}

int th_tmr_is_timeout(void)
{
	return  th_tmr_arg.timeout;

}

/*
Thread event init

*/

void th_arg_init(void*arg)
{
	th_arg_t*ptarg = arg;
	memset(ptarg,0,sizeof(th_arg_t));
}

/*
Thread event post

*/

void th_event_post(void*arg,th_event_t evt, pthread_mutex_t *mutex)
{
	th_arg_t*pta;
	pta = (th_arg_t *)arg;
	pthread_mutex_lock(mutex);
	pta->event = evt;
	pthread_mutex_unlock(mutex);
}

/*
Thread event clear

*/

void th_event_clear(void*arg, pthread_mutex_t *mutex)
{
	th_arg_t*pta;
	pta = (th_arg_t *)arg;
	pthread_mutex_lock(mutex);
	pta->event = TH_NO_EVENT;
	pthread_mutex_unlock(mutex);
}

/*
Thread event get

*/

th_event_t th_event_get(void*arg,pthread_mutex_t *mutex)
{
	th_arg_t*pta;
	th_event_t evt;
	pthread_mutex_lock(mutex);
	pta=(th_arg_t*)arg;
	evt=pta->event;
	pthread_mutex_unlock(mutex);
	return evt;

}


