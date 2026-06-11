/*
================================================================================
                    WINDOWS POLL() BASED CLIENT
                    TCP Client with Timeout Support
================================================================================

This program demonstrates a poll-based client on Windows using Winsock2.
The client connects to a server and can send/receive data with timeout handling.

LEARNING OBJECTIVES:
- Understand how to connect to a server socket
- Implement timeout on send/receive operations using WSAPoll()
- Proper error handling and graceful disconnect
- Endianness conversion (host to network byte order)
- Non-blocking socket operations

================================================================================
*/

#include <winsock2.h>      // Windows sockets API (Winsock2)
#include <ws2tcpip.h>       // For inet_pton() and other TCP/IP helpers
#include <stdio.h>          // Standard I/O for printf, fprintf
#include <conio.h>          // For _getch() to get user input
#include <string.h>         // For memset, strlen
#include <stdlib.h>         // For exit()

// Windows socket library - must link with ws2_32.lib
#pragma comment(lib, "ws2_32.lib")

#define SERVER_IP "127.0.0.1"  // Server IP address (localhost)
#define SERVER_PORT 8888        // Server port number (must match server)
#define BUFFER_SIZE 1024        // Buffer size for sending/receiving data
#define RECV_TIMEOUT 5          // Receive timeout in seconds
#define SEND_TIMEOUT 5          // Send timeout in seconds
#define SERVER_EXIT_SIGNAL "exit"  // Server shutdown message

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
    ========== STEP 2: CREATE CLIENT SOCKET ==========
    
    socket() creates a communication endpoint (a socket).
    
    Parameters explained:
    - AF_INET: Address Family INET means IPv4 (32-bit addresses)
    - SOCK_STREAM: Socket type STREAM means TCP (reliable, connection-oriented)
    - 0: Protocol - 0 means use default protocol for the given family/type combo
         (which is TCP for AF_INET + SOCK_STREAM)
    
    Return value: Socket descriptor (SOCKET type, actually just a handle)
                  INVALID_SOCKET (-1) if creation fails
    */
    SOCKET client_socket = socket(AF_INET, SOCK_STREAM, 0);
    
    if (client_socket == INVALID_SOCKET)
    {
        fprintf(stderr, "[ERROR] socket() creation failed with error: %d\n", WSAGetLastError());
        fprintf(stderr, "Common causes: Invalid address family or socket type.\n");
        WSACleanup();
        return 1;
    }
    
    printf("[SUCCESS] Client socket created successfully\n");

    /*
    ========== STEP 3: CREATE SERVER ADDRESS STRUCTURE ==========
    
    Before connecting, we need to specify where to connect to.
    We create a sockaddr_in structure with the server's address details.
    
    sockaddr_in structure contains:
    - sin_family: Address family (AF_INET for IPv4)
    - sin_port: Port number (MUST be in network byte order - use htons())
    - sin_addr.s_addr: IP address (MUST be in network byte order)
    - sin_zero[8]: Padding (set to 0)
    */
    sockaddr_in server_address;
    
    // Zero out the structure to avoid garbage values
    memset(&server_address, 0, sizeof(server_address));
    
    server_address.sin_family = AF_INET;  // IPv4
    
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
    inet_addr() converts a dotted-decimal IPv4 string to an in_addr structure.
    It's compatible with a wide range of Windows build environments.
    */
    server_address.sin_addr.s_addr = inet_addr(SERVER_IP);
    if (server_address.sin_addr.s_addr == INADDR_NONE)
    {
        fprintf(stderr, "[ERROR] inet_addr() failed - invalid IP address format: %s\n", SERVER_IP);
        closesocket(client_socket);
        WSACleanup();
        return 1;
    }
    
    // Pad the rest of the structure with zeros
    memset(&server_address.sin_zero, 0, sizeof(server_address.sin_zero));
    
    printf("[INFO] Server address structure created for %s:%u\n", SERVER_IP, SERVER_PORT);

    /*
    ========== STEP 4: CONNECT TO SERVER ==========
    
    connect() initiates a connection to the remote server.
    This establishes a TCP connection to the server's listening socket.
    
    Parameters explained:
    - client_socket: The client socket created earlier
    - (sockaddr *)&server_address: Pointer to the server's address structure
    - sizeof(server_address): Size of the address structure
    
    Return value: 0 on success, SOCKET_ERROR if connection fails
    
    This call will block until the connection succeeds or fails.
    */
    printf("\n[INFO] Attempting to connect to server...\n");
    
    int connect_result = connect(client_socket, 
                                 (sockaddr *)&server_address, 
                                 sizeof(server_address));
    
    if (connect_result == SOCKET_ERROR)
    {
        fprintf(stderr, "[ERROR] connect() failed with error: %d\n", WSAGetLastError());
        fprintf(stderr, "Common causes: Server not running, wrong IP/port, firewall blocking.\n");
        closesocket(client_socket);
        WSACleanup();
        return 1;
    }
    
    printf("[SUCCESS] Connected to server at %s:%u\n", SERVER_IP, SERVER_PORT);
    printf("[INFO] Type 'exit' and press Enter anytime to close this client.\n\n");

    /*
    ========== STEP 5: CLIENT COMMUNICATION LOOP WITH POLL() ==========
    
    The client communicates with the server using a loop that:
    1. Gets user input
    2. Sends data to server
    3. Waits for server response with timeout
    4. Receives and displays response
    */
    
    char input_buffer[BUFFER_SIZE];
    char receive_buffer[BUFFER_SIZE];
    
    while (1)
    {
        // Get user input
        printf("Enter message (or 'exit' to disconnect): ");
        
        if (fgets(input_buffer, BUFFER_SIZE, stdin) == NULL)
        {
            fprintf(stderr, "[ERROR] fgets() failed\n");
            break;
        }
        
        // Remove newline character from fgets
        int input_length = strlen(input_buffer);
        if (input_length > 0 && input_buffer[input_length - 1] == '\n')
        {
            input_buffer[input_length - 1] = '\0';
            input_length--;
        }
        
        // Check for client shutdown command
        if (_stricmp(input_buffer, "exit") == 0)
        {
            printf("[INFO] exit command received. Disconnecting from server...\n");
            break;
        }

        /*
        ===== SEND DATA TO SERVER =====
        
        send() transmits data through a connected socket.
        
        Parameters explained:
        - client_socket: The socket to send through
        - input_buffer: Pointer to the data to send
        - strlen(input_buffer): Number of bytes to send
        - 0: Flags (0 means standard blocking send)
        
        Return value:
        - > 0: Number of bytes sent successfully
        - SOCKET_ERROR: An error occurred
        
        Note: send() may not send all bytes in one call, but for small messages
        it typically does. For large data, we should loop and send in chunks.
        */
        int send_result = send(client_socket, input_buffer, (int)strlen(input_buffer), 0);
        
        if (send_result == SOCKET_ERROR)
        {
            fprintf(stderr, "[ERROR] send() failed with error: %d\n", WSAGetLastError());
            break;
        }
        
        printf("[SENT] %d bytes sent to server\n", send_result);

        /*
        ===== WSAPoll() FOR RECEIVE WITH TIMEOUT =====
        
        Before calling recv(), we use WSAPoll() to check if data is available
        and to implement a timeout. This prevents the program from hanging
        if the server doesn't respond.
        */
        WSAPOLLFD poll_fd;
        poll_fd.fd = client_socket;
        poll_fd.events = POLLRDNORM;
        poll_fd.revents = 0;
        
        int poll_result = WSAPoll(&poll_fd, 1, RECV_TIMEOUT * 1000);
        
        if (poll_result == SOCKET_ERROR)
        {
            fprintf(stderr, "[ERROR] WSAPoll() failed with error: %d\n", WSAGetLastError());
            break;
        }
        else if (poll_result == 0)
        {
            printf("[WARNING] WSAPoll() timeout - no response from server within %d seconds\n\n", RECV_TIMEOUT);
            continue;
        }
        
        if (poll_fd.revents & (POLLERR | POLLHUP | POLLNVAL))
        {
            printf("[WARNING] Connection error or hang-up detected\n");
            break;
        }
        
        if (!(poll_fd.revents & POLLRDNORM))
        {
            continue;
        }

        /*
        ===== RECEIVE DATA FROM SERVER =====
        
        recv() receives data from a connected socket.
        We know data is available because WSAPoll() told us so.
        
        Parameters explained:
        - client_socket: Socket to receive from
        - receive_buffer: Pointer to buffer where data will be stored
        - BUFFER_SIZE: Maximum number of bytes to receive
        - 0: Flags (0 means standard blocking receive)
        
        Return value:
        - > 0: Number of bytes received
        - 0: Connection closed by server (graceful close)
        - SOCKET_ERROR: An error occurred
        */
        int recv_result = recv(client_socket, receive_buffer, BUFFER_SIZE, 0);
        
        if (recv_result == SOCKET_ERROR)
        {
            fprintf(stderr, "[ERROR] recv() failed with error: %d\n", WSAGetLastError());
            break;
        }
        else if (recv_result == 0)
        {
            printf("[INFO] Connection closed by server\n");
            break;
        }
        else
        {
            if (recv_result == (int)strlen(SERVER_EXIT_SIGNAL) &&
                memcmp(receive_buffer, SERVER_EXIT_SIGNAL, recv_result) == 0)
            {
                printf("[INFO] Server shutdown signal received. Disconnecting...\n");
                break;
            }

            printf("[RECEIVED] %d bytes from server: ", recv_result);
            
            // Display received data
            for (int i = 0; i < recv_result; i++)
            {
                if (isprint((unsigned char)receive_buffer[i]))
                    printf("%c", receive_buffer[i]);
                else
                    printf("[0x%02X]", (unsigned char)receive_buffer[i]);
            }
            printf("\n\n");
        }
    }

    /*
    ========== CLEANUP ==========
    Close socket and clean up Winsock2 library
    */
    
    printf("\n[INFO] Closing socket...\n");
    
    /*
    closesocket() closes a socket and releases its resources.
    
    Parameters explained:
    - client_socket: The socket to close
    
    Return value: 0 on success, SOCKET_ERROR on failure
    
    Important: After calling closesocket(), you cannot use this socket anymore.
    */
    if (closesocket(client_socket) == SOCKET_ERROR)
    {
        fprintf(stderr, "[WARNING] closesocket() failed with error: %d\n", WSAGetLastError());
    }
    
    printf("[INFO] Socket closed\n");
    
    /*
    WSACleanup() releases all resources used by Winsock2.
    Must be called before program termination.
    Should be called once for each WSAStartup() call.
    */
    WSACleanup();
    
    printf("[SUCCESS] Client shutdown complete\n");
    return 0;
}
