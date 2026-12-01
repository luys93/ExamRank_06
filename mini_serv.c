#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <netinet/in.h>

int ids[65536], count = 0, maxfd = 0;

char *msgs[65536], rbuf[1001], wbuf[64];

fd_set afds, rfds, wfds;

void err(char *s)
{
    write(2, s, strlen(s));
    exit(1);
}

void sendall(int me, char *buf)
{
    for(int fd = 0; fd <= maxfd; fd++)
    {
        if(FD_ISSET(fd, &wfds) && fd != me)
            send(fd, buf, strlen(buf), 0);
    }
}

int main(int ac, char **av)
{
    if(ac != 2)
        err("Wrong number of arguments\n");
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if(sock < 0)
        err("Fatal Error\n");

    struct sockaddr_in a;
    bzero(&a, sizeof(a));
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(0x7F000001);
    a.sin_port = htons(atoi(av[1]));
    
    if(bind(sock, (struct sockaddr*)&a, sizeof(a)) || listen(sock, 128))
        err("Fatal Error\n");

    FD_ZERO(&afds);
    FD_SET(sock, &afds);
    maxfd = sock;

    while(1)
    {
        rfds = wfds = afds;
        if(select(maxfd + 1, &rfds, &wfds, 0, 0) < 0)
            err("Fatal Error\n");

        for(int fd = 0; fd <= maxfd; fd++)
        {
            if(!FD_ISSET(fd, &rfds))
                continue;
            if(fd == sock)
            {
                int c = accept(sock, 0, 0);
                if(c < 0)
                    continue;
                if(c > maxfd)
                    maxfd = c;
                ids[c] = count++;
                msgs[c] = 0;
                FD_SET(c, &afds);
                sprintf(wbuf, "server: client %d just arrived\n", ids[c]);
                sendall(c, wbuf);
                break;
            }
            int n = recv(fd, rbuf, 1000, 0);
            if(n <= 0)
            {
                sprintf(wbuf, "server: client %d just left\n", ids[fd]);
                sendall(fd, wbuf);
                free(msgs[fd]);
                msgs[fd] = 0;
                FD_CLR(fd, &afds);
                close(fd);
                break;
            }
            rbuf[n] = 0;
            int len = msgs[fd] ? strlen(msgs[fd]) : 0;
            char *temp = realloc(msgs[fd], len + n + 1);
            if(!temp)
                err("Fatal Error\n");
            strcpy(temp + len, rbuf);
            msgs[fd] = temp;

            char *p = temp, *nl;
            
            while((nl = strstr(p, "\n")))
            {
                char save = nl[1];
                nl[1] = 0;
                sprintf(wbuf, "client %d: ", ids[fd]);
                sendall(fd, wbuf);
                sendall(fd, p);
                nl[1] = save;
                p = nl + 1;
            }
            char *rest = calloc(strlen(p) + 1, 1);
            if(!rest)
                err("Fatal Error\n");
            strcpy(rest, p);
            free(msgs[fd]);
            msgs[fd] = rest;
        }
    }
}