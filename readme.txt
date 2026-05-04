README
Author: Rojan Banmali (rb3199)
CSEE4119
Udpchat Application
========================================

1) Description
Uptchat application is a simple chat application that demostrates application
layer protocol design that ensures reliable message delivery. The application
has been written in C for Linux (Ubuntu 18.04) using gcc compiler.

2) Compile
The project can be compiled easily with provided makefile.

$./make

3) Useage

3.1) Server Mode:
$./udpchat -s server_port
server_port: Ranges from 1024-65535

3.1.1) Available commands in server mode:

>>> list
[Show list of clients.]

>>>CTRL-D
[Quit application]

>>> ping client_name
[Ping client from server to see if client is online.]

!! Note: all invalid commands are ignored by the program.

3.2) Client Mode:
$./udpchat -c client_name server_ip server_port client_port

!!Please use 0.0.0.0 for server_ip when running client and server on
the same machine.

client_name: This is the nickname of the client. Maximum allowed characters for
the client is defined CLIENT_NAME_CHAR_MAX.
server_ip: Server ip needs to be entered in dotted decimal format. Example: 10.120.1.1
server_port: Ranges from PORT_MIN - PORT_MAX (1024-65535)
client_port: Ranges from PORT_MIN - PORT_MAX (1024-65535)

3.2.1) Available commands in client mode:

>>> list
[Show list of clients.]

>>>CTRL-D
[Quit application]

>>> reg
[Make client online]

>>>dereg
[Make client offline]

>>> send client_name [message]
[Sends [client_name] "message"]

!! Note: message to self is ignored.

!! Note: all invalid commands are ignored by the program.

4) Project Files and brief description

updchat.h: project settings, data types and prototypes are defined in this file.
main.c   : main entry. Handle command line arguments.
server.c : handle server mode operation.
client.c : handle client mode operation.
sock.c   : socket related functions are defined here.
list.c   : linked list related functions are defined here.
th.c     : thread and timer related functions are defined here.

5)Pseudo code

The following call tree along with pseudo code shows the basic organization and
working of the application code:
===============================================================================
a)(main.c)
main()
    |
server_main()...[if("-s")]
    |
client_main()...[if("-c")]
    |
[end]
----------------------------------

b.1)(server.c)
server_main()
    |
[init socket]
    |
[start th_server_reciever thread]
    |
[loop start]
    |
[scan user commands]...[fgets(..stdin)]
    |
[post messages to th_server_reciever]...[th_post_message()]
    |
[loop end]
-----------------------------------

b.2)(server.c)
th_server_reciever()
    |
[loop start]
    |
[read posted events]...[th_event_get()]
    |
[read socket data]....[get_sock_data()]
    |
[execute server state machine]...[server_sm]
    |
[loop end]
----------------------------------

c.1)(client.c)
client_main()
    |
[init socket]
    |
[start th_client_reciever thread]
    |
[loop start]
    |
[scan user commands]...[fgets(..stdin)]
    |
[post messages to th_client_reciever]...[th_post_message()]
    |
[loop end]
----------------------------------

c.2)(client.c)
th_client_reciever()
    |
[loop start]
    |
[read posted events]...[th_event_get()]
    |
[read socket data]....[get_sock_data()]
    |
[execute client state machine]...[client_sm]
    |
[loop end]
===============================================================================

6) Brief Code description

udpchat.h contains all project related configuration, settings, and data
structures used for the entire project. The program entry point, main checks
for valid command line arguments and based on the argument the program then
enters either server_main() or client_main().

server_main() starts th_server_reciever() thread. The user inputs are handled
by server_main thread, whereas all socket related functions and server sate
machine is handled by th_server_reciever thread.

Similarly, client_main() starts th_client_reciever() thread. The user inputs
are handled by client_main thread where as all the socket related functions and
server sate machine are handled by th_client_reciever thread.

The server_main and client_main threads communicate with their respective
th_server_reciever() and th_client_reciever() threads by passing event
messages. A very basic event driven apporach without any event queueing
or buffering has been implemented.

All incoming messages in the socket are read by funtion sock_get_data()
and copied in recieve buffer, rx_buf.The data in rx_buf is then parsed and
handled by the state machine.

sock_get_data() calls recvfrom() to read the data in the socket which is
by default a blocking call. To avoid blocking, select() function is used
to read data only when it is available in the socket.

Messages typed by the client are handled in client_main(). The messages are
copied to a new dynamically allocated th_arg_t event. The event is consumed
by th_client_reciever() thread and allocated memory is freed when the handling
of the message is completed. The application will ignore new messages typed by
the user until previous message has been handled completely. The memory for
messages generated by the state machine such as ACK, deregister, etc. are also
allocated dynamically and freed once they are handled. All dynamically
allocated messages are copied to tx_buf and send out of socket using sendto()
funtion.

Clients are stored as linked list. client_t data type defines the data
structure of client. When a new client registers, client_list_add() function
is invoked. The server dynamically creates new client object and adds the
object to client linked list. When a client deregisters, client_list_delete()
is invoked and client is removed from the linked list and the memory is freed.

When client registers or degisters the list is broadcasted to all online
clients. The clients locally update their client list by invoking
client_list_add() and client_list_delete().

th_tmr_sleep() thread is used to create deterministic timer events for
the sate machine to implement functions like message timeout.

Offline messages for clients are stored in a text file. File with file
name [client_name].txt is created when the server needs to store an offline
message. Date is added to the text message. If the file exist, new messages
are appeneded at the end of the file. When the client comes back online the
messages are read and sent to the client. The file is then deleted.

Custom threadsafe console_write() function is used write to terminal
instead of printf.

The sate machine of client and server has been programmed to follow the
project requirement.

See test results in test.txt.

7) Data structure used:

7.1) client_t: Client linked list object.
        name: nick name of client
        online: online status of client
        sockaddr: sockaddr_in socket adress structre
        next*: client_t pointer


7.2) th_arg_t: Event structure
        event: event th_event_t
        *cp: client_t pointer;
        *vp: void pointer. This memory pointer points to dynamically allocated
             message memory.
        len: length of memory pointed by vp;
        counter: send message try counter;
        lock: client_main() cannot post new message until lock is cleared (0)

7.3) th_tmr_arg_t: timer structure
        msec:    time out time in milli-seconds
        timeout: timeout flag. When timer_stop() is called this flag is set.
                 timer_start() clears this flag and starts the timer.
                 Once the timer completes this flag is set.

7.4) client_sm_t: Client state machine states. See udpchat.h.

7.5) server_sm_t: Server state machine states. See udpchat.h.

7.6) command_t: Message command header type. See udpchat.h.

7.7) th_event_t: Thread event type. See udpchat.h.

8)Socket Message format:

The following are the messaging format used.

See udpchat.h for description of command_t.

reg message:
reg fail message:
dereg message:
dereg ack:
server to client ping:
message ack:
offline message ack:

|command_t| + |client_name|


client list broadcast:
|command_t| + |number of clients (n)| + |client_t (1)|...+ |client_t (n)|

online message:
offline message:
|command_t| + |reciever_name| + |sender_name| + |text_message|

9)Debug functions

print_array() function can be used to print message arrays to debug
message parsing.

#define udpchat_debug can be uncommented in udpchat.h to see more
detailed print out

10) Known Issue

10.1) The maximum number of characters that a message can contain is
defined by KEY_CHAR_MAX (1024). The message is turncated if this limit
is exceeded. This issue can be solved by implementing messaging queue.




