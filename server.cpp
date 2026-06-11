/*
================================================================================
                    WINDOWS POLL() BASED SERVER
                  TCP Server with Multiple Client Support
================================================================================

This program demonstrates a poll-based server on Windows using Winsock2.
The server can handle multiple clients simultaneously using WSAPoll(),
a multiplexing technique that monitors multiple sockets for activity.

LEARNING OBJECTIVES:
- Understand WSAPoll() on Windows (Winsock2)
- Handle multiple client connections without threading
- Implement timeout mechanism with poll()
- Proper error handling and graceful shutdown
- Endianness conversion (host to network byte order)

================================================================================
*/

#include <winsock2.h>      // Windows sockets API (Winsock2)
#include <ws2tcpip.h>       // For inet_pton(), INET_ADDRSTRLEN, and other TCP/IP helpers
#include <stdio.h>          // Standard I/O for printf, fprintf
#include <conio.h>          // For _kbhit() to check keyboard input without blocking
#include <string.h>         // For memset, strncpy
#include <stdlib.h>         // For exit()
#include <ctype.h>          // For isprint()
#include <iostream>         // For std::getline()
#include <string>           // For std::string

// Windows socket library - must link with ws2_32.lib
#pragma comment(lib, "ws2_32.lib")

#define SERVER_PORT 8888    // Port number where server will listen
#define BACKLOG 5           // Maximum pending connections queue
#define BUFFER_SIZE 1024    // Buffer size for receiving data
#define POLL_TIMEOUT 1      // poll() timeout in seconds (for responsiveness)
#define SERVER_EXIT_SIGNAL "exit"  // Message sent to clients when server shuts down

int main()
{
    /*
    ========== STEP 1: INITIALIZE WINSOCK2 ==========
    
    Before using any Winsock2 functions, we must initialize the library.
    WSAStartup() sets up the Windows Sockets library.
    
    Parameters explained:
    - MAKEWORD(2,2): Version number. First byte=2 (major), second byte=2 (minor)
                     So we're requesting Winsock version 2.2
    - &wsa: Pointer to WSADATA structure that receives details about the 
            Windows Sockets implementation
    
    Return value: 0 on success, non-zero error code on failure
    */
    WSADATA wsa;
    int wsa_result = WSAStartup(MAKEWORD(2, 2), &wsa);
    
    if (wsa_result != 0)
    {
        fprintf(stderr, "[ERROR] WSAStartup() failed with error code: %d\n", wsa_result);
        fprintf(stderr, "This typically means Winsock2 is not installed or there's a version mismatch.\n");
        return 1;
    }
    
    printf("[SUCCESS] Winsock2 library initialized (Version: %d.%d)\n", 
           HIBYTE(wsa.wVersion), LOBYTE(wsa.wVersion));

    /*
    ========== STEP 2: CREATE SERVER SOCKET ==========
    
    socket() creates a communication endpoint (a socket).
    
    Parameters explained:
    - AF_INET: Address Family INET means IPv4 (32-bit addresses)
    - SOCK_STREAM: Socket type STREAM means TCP (reliable, connection-oriented)
    - 0: Protocol - 0 means use default protocol for the given family/type combo
         (which is TCP for AF_INET + SOCK_STREAM)
    
    Return value: Socket descriptor (SOCKET type, actually just a handle)
                  INVALID_SOCKET (-1) if creation fails
    */
    SOCKET server_socket = socket(AF_INET, SOCK_STREAM, 0);
    
    if (server_socket == INVALID_SOCKET)
    {
        fprintf(stderr, "[ERROR] socket() creation failed with error: %d\n", WSAGetLastError());
        fprintf(stderr, "Common causes: Invalid address family or socket type.\n");
        WSACleanup();  // Clean up before exit
        return 1;
    }
    
    printf("[SUCCESS] Server socket created successfully\n");

    /*
    ========== STEP 3: BIND SERVER SOCKET TO ADDRESS ==========
    
    Before accepting connections, we must bind the socket to a specific port.
    This tells the OS that this socket will listen on that port.
    
    First, we need to fill a sockaddr_in structure with the address details.
    
    sockaddr_in structure contains:
    - sin_family: Address family (AF_INET for IPv4)
    - sin_port: Port number (MUST be in network byte order - use htons())
    - sin_addr.s_addr: IP address (MUST be in network byte order - use htonl())
                       INADDR_ANY (0x00000000) means "all available interfaces"
    - sin_zero[8]: Padding (set to 0)
    */
    sockaddr_in server_address;
    
    // Zero out the structure to avoid garbage values
    memset(&server_address, 0, sizeof(server_address));
    
    server_address.sin_family = AF_INET;        // IPv4
    
    /*
    htons() = Host TO Network Short
    - 'h' means 'host' byte order (whatever byte order the CPU uses)
    - 'n' means 'network' byte order (big-endian)
    - 's' means 'short' (16-bit, 2 bytes)
    
    Network protocols use big-endian byte order (called "network byte order").
    Most modern CPUs (x86/x64) use little-endian. htons() converts between them.
    
    Example: 8888 in little-endian (CPU) = 0x78 0x22
             When sent over network = 0x22 0x78 (big-endian)
    htons() handles this conversion automatically.
    */
    server_address.sin_port = htons(SERVER_PORT);
    
    /*
    htonl() = Host TO Network Long
    - Similar to htons() but for 32-bit values (long)
    
    INADDR_ANY (defined as 0) means the socket will listen on ALL available
    network interfaces on this machine (both localhost and network adapters).
    Converted to network byte order.
    */
    server_address.sin_addr.s_addr = htonl(INADDR_ANY);
    
    // Pad the rest of the structure with zeros
    memset(&server_address.sin_zero, 0, sizeof(server_address.sin_zero));
    
    /*
    bind() associates the socket with a specific local address and port.
    
    Parameters explained:
    - server_socket: The socket to bind
    - (sockaddr *)&server_address: Pointer to address structure (cast required)
    - sizeof(server_address): Size of the address structure
    
    Return value: 0 on success, SOCKET_ERROR if binding fails
    */
    int bind_result = bind(server_socket, (sockaddr *)&server_address, sizeof(server_address));
    
    if (bind_result == SOCKET_ERROR)
    {
        fprintf(stderr, "[ERROR] bind() failed with error: %d\n", WSAGetLastError());
        fprintf(stderr, "Common causes: Port already in use, insufficient permissions.\n");
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }
    
    printf("[SUCCESS] Socket bound to address 0.0.0.0:%d\n", SERVER_PORT);

    /*
    ========== STEP 4: LISTEN FOR INCOMING CONNECTIONS ==========
    
    listen() marks the socket as a passive socket that will accept incoming
    connections. The socket must be bound before calling listen().
    
    Parameters explained:
    - server_socket: The socket to mark as listening
    - BACKLOG: Maximum number of pending connections in the queue
              If a connection arrives when queue is full, it gets rejected
    
    Return value: 0 on success, SOCKET_ERROR on failure
    */
    int listen_result = listen(server_socket, BACKLOG);
    
    if (listen_result == SOCKET_ERROR)
    {
        fprintf(stderr, "[ERROR] listen() failed with error: %d\n", WSAGetLastError());
        closesocket(server_socket);
        WSACleanup();
        return 1;
    }
    
    printf("[SUCCESS] Server listening on port %d with backlog of %d\n", SERVER_PORT, BACKLOG);
    printf("[INFO] Type 'quit' and press Enter anytime to shut down the server.\n\n");

    /*
    ========== STEP 5: POLL() LOOP FOR MULTIPLEXING ==========
    
    WSAPoll() is a multiplexing mechanism that:
    1. Monitors multiple sockets for activity
    2. Blocks until one or more sockets are ready or timeout occurs
    3. Returns which sockets are ready for reading/writing
    
    Key data structures:
    - WSAPOLLFD: A poll descriptor structure
      - fd: Socket descriptor
      - events: Requested events to monitor
      - revents: Events that occurred
    
    - timeout: Milliseconds to wait before returning
    */
    
    WSAPOLLFD poll_fds[11];   // poll descriptors: 1 server socket + up to 10 client sockets
    SOCKET client_sockets[10];
    int num_clients = 0;        // Current number of connected clients
    bool server_running = true; // Flag to exit gracefully from nested loops
    
    // Main server loop - runs until operator types 'quit' and presses Enter
    while (server_running)
    {
        /*
        Check if the operator typed a shutdown command. Use std::getline() so the command
        is processed only after Enter is pressed.
        */
        if (_kbhit())
        {
            std::string stdin_line;
            std::getline(std::cin, stdin_line);
            if (_stricmp(stdin_line.c_str(), "quit") == 0)
            {
                printf("\n[INFO] 'quit' entered. Shutting down server gracefully...\n");
                break;
            }
        }
        
        // Build the poll descriptor list for the listening socket and all clients.
        poll_fds[0].fd = server_socket;
        poll_fds[0].events = POLLRDNORM;
        poll_fds[0].revents = 0;
        for (int i = 0; i < num_clients; i++)
        {
            poll_fds[i + 1].fd = client_sockets[i];
            poll_fds[i + 1].events = POLLRDNORM;
            poll_fds[i + 1].revents = 0;
        }
        
        int poll_result = WSAPoll(poll_fds, num_clients + 1, POLL_TIMEOUT * 1000);
        if (poll_result == SOCKET_ERROR)
        {
            fprintf(stderr, "[ERROR] WSAPoll() failed with error: %d\n", WSAGetLastError());
            break;
        }
        else if (poll_result == 0)
        {
            // Timeout occurred - no sockets had activity
            continue;
        }
        
        // Accept new connections when the listening socket is readable.
        if (poll_fds[0].revents & POLLRDNORM)
        {
            printf("\n[INFO] New incoming connection detected...\n");
            sockaddr_in client_address;
            int client_address_size = sizeof(client_address);
            SOCKET client_socket = accept(server_socket, 
                                         (sockaddr *)&client_address, 
                                         &client_address_size);
            
            if (client_socket == INVALID_SOCKET)
            {
                fprintf(stderr, "[ERROR] accept() failed with error: %d\n", WSAGetLastError());
                continue;
            }
            
            char client_ip[INET_ADDRSTRLEN];
            strncpy(client_ip, inet_ntoa(client_address.sin_addr), INET_ADDRSTRLEN);
            client_ip[INET_ADDRSTRLEN - 1] = '\0';
            unsigned short client_port = ntohs(client_address.sin_port);
            printf("[SUCCESS] Client connected from %s:%u\n", client_ip, client_port);
            
            if (num_clients < 10)
            {
                client_sockets[num_clients] = client_socket;
                num_clients++;
                printf("[INFO] Total clients connected: %d\n", num_clients);
            }
            else
            {
                fprintf(stderr, "[WARNING] Maximum clients (%d) reached, rejecting new connection\n", 10);
                closesocket(client_socket);
            }
        }
        
        // Check each connected client for readability or error conditions.
        for (int i = 0; i < num_clients; i++)
        {
            WSAPOLLFD &pfd = poll_fds[i + 1];
            SOCKET client_socket = client_sockets[i];
            
            if (pfd.revents == 0)
                continue;
            
            if (pfd.revents & (POLLERR | POLLHUP | POLLNVAL))
            {
                printf("[INFO] Client connection closed or error detected\n");
                closesocket(client_socket);
                
                for (int j = i; j < num_clients - 1; j++)
                    client_sockets[j] = client_sockets[j + 1];
                num_clients--;
                i--;
                continue;
            }
            
            if (pfd.revents & POLLRDNORM)
            {
                char buffer[BUFFER_SIZE];
                int recv_result = recv(client_socket, buffer, BUFFER_SIZE, 0);
                
                if (recv_result == SOCKET_ERROR)
                {
                    fprintf(stderr, "[ERROR] recv() failed with error: %d\n", WSAGetLastError());
                    closesocket(client_socket);
                    for (int j = i; j < num_clients - 1; j++)
                        client_sockets[j] = client_sockets[j + 1];
                    num_clients--;
                    i--;
                }
                else if (recv_result == 0)
                {
                    printf("[INFO] Client disconnected gracefully\n");
                    closesocket(client_socket);
                    for (int j = i; j < num_clients - 1; j++)
                        client_sockets[j] = client_sockets[j + 1];
                    num_clients--;
                    i--;
                    printf("[INFO] Total clients connected: %d\n", num_clients);
                }
                else
                {
                    printf("[CLIENT DATA] %d bytes: ", recv_result);
                    for (int j = 0; j < recv_result; j++)
                    {
                        if (isprint((unsigned char)buffer[j]))
                            printf("%c", buffer[j]);
                        else
                            printf("[0x%02X]", (unsigned char)buffer[j]);
                    }
                    printf("\n");
                    
                    printf("Reply to client : ");
                    fflush(stdout);
                    
                    std::string reply;
                    if (!std::getline(std::cin, reply))
                    {
                        fprintf(stderr, "[ERROR] stdin closed while reading reply\n");
                        server_running = false;
                        break;
                    }
                    
                    if (_stricmp(reply.c_str(), "quit") == 0)
                    {
                        printf("[INFO] 'quit' entered. Shutting down server gracefully...\n");
                        server_running = false;
                        break;
                    }
                    
                    int send_result = send(client_socket, reply.c_str(), (int)reply.size(), 0);
                    
                    if (send_result == SOCKET_ERROR)
                    {
                        fprintf(stderr, "[ERROR] send() failed with error: %d\n", WSAGetLastError());
                    }
                    else
                    {
                        printf("[REPLY SENT] %d bytes sent to client\n\n", send_result);
                    }
                }
            }
        }
    }

    /*
    ========== CLEANUP ==========
    Close all open sockets and clean up Winsock2 library
    */
    
    printf("\n[INFO] Sending shutdown signal to all connected clients...\n");
    for (int i = 0; i < num_clients; i++)
    {
        send(client_sockets[i], SERVER_EXIT_SIGNAL, (int)strlen(SERVER_EXIT_SIGNAL), 0);
        closesocket(client_sockets[i]);
    }
    
    printf("[INFO] Closing listening socket...\n");
    closesocket(server_socket);
    
    /*
    WSACleanup() releases all resources used by Winsock2.
    Must be called before program termination.
    Should be called once for each WSAStartup() call.
    */
    WSACleanup();
    
    printf("[SUCCESS] Server shutdown complete\n");
    return 0;
}
