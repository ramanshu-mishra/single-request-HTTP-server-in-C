/* sock_init.c */

#include <string.h>
#if defined(_WIN32)

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0600
#define ISVALIDSOCKET(s) ((s) != INVALID_SOCKET)
#define CLOSESOCKET(s) closesocket(s)
#define GETSOCKETERRNO() (WSAGetLastError())
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#pragma comment(lib, "ws2_32.lib")

#else

#include <sys/types.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <errno.h>
#define ISVALIDSOCKET(s) ((s) >= 0)
#define CLOSESOCKET(s) close(s)
#define GETSOCKETERRNO() (errno)
#define SOCKET int

#endif
#ifndef IPV6_V6ONLY
#define IPV6_V6ONLY 27
#endif

#include <stdio.h>
#include<time.h>
#include<string.h>


char* getTime();

int main()
{

#if defined(_WIN32) 
WSADATA d; 
if (WSAStartup(MAKEWORD(2, 2), &d)) {   
fprintf(stderr, "Failed to initialize.");
return 1;
}
#endif


struct addrinfo hints;
memset(&hints, 0, sizeof(hints));
hints.ai_family = AF_INET6;
hints.ai_socktype = SOCK_STREAM,
hints.ai_flags = AI_PASSIVE; //this option tells the os to choose whatever network interface that is available to listen with given family and socktype

struct addrinfo *binding_address;
printf("getting address info of available network interface\n");
if(getaddrinfo(0, "1324", &hints, &binding_address)){
    perror("getaddrinfo failed\n");
    return 1;
}

printf("creating a socket\n");
SOCKET server_socket = socket(binding_address->ai_family, binding_address->ai_socktype, binding_address->ai_protocol);

if(!ISVALIDSOCKET(server_socket)){
    perror("socket() could not be initialized");
    return 1;
}


// now before binding the sockaddr to initialized socket I am toggling the IPV6_V6ONLY option to 0(default 1) so that my program can support dual stack configuration which means it could support both ipv4 and ipv6 clients using only ipv6 socket;

// for this we use the setsockopt() function
int option = 0;
if(setsockopt(server_socket, IPPROTO_IPV6, IPV6_V6ONLY, &option, sizeof(option))){
    perror("setsockopt failed");
    CLOSESOCKET(server_socket);
    return -1;
}
int yes = 1;
setsockopt(server_socket, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes)); // this option ensure that server reuses a port even when it is in TIME_WAIT phase 

printf("binding socket to network interface\n");
if(bind(server_socket, binding_address->ai_addr, binding_address->ai_addrlen)){
    perror("could not bind socket with socket address info\n");
    CLOSESOCKET(server_socket);
    return 1;
}


// following is the way to get information about the socket ip and service(port)

struct sockaddr_in6 socket_address;
socklen_t socket_len = sizeof(socket_address);
if(getsockname(server_socket, (struct sockaddr*)&socket_address, &socket_len)<0){
    perror("could not get socket name and service info\n");
    CLOSESOCKET(server_socket);
    return -1;
}




if(listen(server_socket, 10)<0){
    fprintf(stderr, "%s %d :  %d", "cannot listen at port", ntohs(socket_address.sin6_port), GETSOCKETERRNO());
    CLOSESOCKET(server_socket);
    return 1;
}

printf("listening at port %d\n", ntohs(socket_address.sin6_port));

freeaddrinfo(binding_address); // we dont require the bindaddress anymore so released it from the memory.

printf("Waiting for client\n");

struct sockaddr_storage client_address; 
socklen_t clientaddr_len = sizeof(client_address);
SOCKET client_socket = accept(server_socket, (struct sockaddr*)&client_address, &clientaddr_len);

if(!ISVALIDSOCKET(client_socket)){
    perror("invalid client socket\n");
    CLOSESOCKET(server_socket);
    return 1;
}


// lets print the client address and service(port) that has connected to us; 
// we can use getpeername similar to getsockname (getsock name is for local endpoints and getpeername is for remote clients)
// but getnameinfo is portable for both unix and windows so I'll use that;



char address_buf[100];
char port_buf[100];
if(getnameinfo((struct sockaddr*)&client_address, clientaddr_len, address_buf, sizeof(address_buf), port_buf, sizeof(port_buf), NI_NUMERICHOST|NI_NUMERICSERV)){
    perror("could not resolve host name and port [ getnameinfo() ]\n");
    CLOSESOCKET(server_socket);
    CLOSESOCKET(client_socket);
    return 1;
}

printf("client ip : %s | port: %s\n", address_buf, port_buf );


printf("recieving data from client\n");

char client_buf[1024];
int recieved_bytes = recv(client_socket, client_buf, sizeof(client_buf), 0);
if(recieved_bytes>0){
    printf("recieved %d bytes from the client\n", recieved_bytes);
}
else{
    perror("something went wrong while recieving data from client\n");
    CLOSESOCKET(server_socket);
    CLOSESOCKET(client_socket);
    return 1;
}


char *response =
"HTTP/1.1 200 OK\r\n"
"Connection: close\r\n"
"Content-Type: text/plain\r\n"
"\r\n"
"I'm Ramamshu Sharan Mishra\r\n"
"Its my first time playing with the socket API\r\n"
"The local time is: ";
char *localTime = getTime();
int b1 = send(client_socket, response, strlen(response), 0);
int b2 = send(client_socket, localTime, strlen(localTime), 0);

printf("total bytes sent %d\n", b1+b2);
printf("closing client connection...\n");

CLOSESOCKET(client_socket); // closing client socket is necessary while implementing HTTP server since terminating connection indicates that the server has completely sent the response;
printf("closed client socket\n");

// since I was implementing only a single http request response I should close the server_socket too;
CLOSESOCKET(server_socket);

printf("closed server socket\n");




#if defined(_WIN32)
 WSACleanup();
#endif


return 0;
}


char* getTime(){
    time_t timer;
    time(&timer);
    return ctime(&timer);
}