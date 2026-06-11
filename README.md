# Windows Socket poll() Based Client-Server Implementation

## Overview

This project demonstrates a practical implementation of the **WSAPoll() API** for socket multiplexing on Windows using Winsock2 (Windows Sockets 2). It includes a multi-client echo server and a client with timeout support, both with extensive inline comments explaining every API call and parameter.

## Features

✅ **Multi-client Support** - Server handles multiple simultaneous client connections using WSAPoll()  
✅ **Timeout Handling** - Both server and client implement timeout mechanisms  
✅ **Graceful Shutdown** - Server quits on `quit`, client closes on `exit`  
✅ **Shutdown Signal** - Server sends `exit` to all connected clients before closing  
✅ **Operator-Controlled Responses** - Server prints client payload and replies per client  
✅ **Error Handling** - Comprehensive error checking for all Windows Socket API calls  
✅ **Endianness Conversion** - Proper use of htons(), htonl(), ntohs(), ntonl()  
✅ **Educational Comments** - Every line includes detailed explanations of:
  - What API/function is being used
  - What parameters it accepts
  - What parameters we're using and why
  - What they mean in the context of networking

## Architecture

### Server (server.cpp)
- **Listening Socket**: Listens on port 8888 for incoming connections
- **poll() Multiplexing**: Monitors multiple client sockets simultaneously using WSAPoll()
- **Connection Handling**: Accepts new clients without blocking other clients
- **Operator-Controlled Replies**: Prints client payload and sends a reply typed by the operator
- **Graceful Disconnect**: Handles client disconnections cleanly

### Client (client.cpp)
- **Connection**: Connects to server at localhost:8888
- **Timeout on Receive**: Uses WSAPoll() with 5-second timeout to wait for response
- **User Input**: Gets input from user and sends to server
- **Response Display**: Displays echoed response from server
- **Clean Exit**: Gracefully disconnects on user command

## Key Concepts Explained

### 1. **select() Function**
The heart of this implementation. select() monitors multiple sockets and blocks until at least one is ready for I/O or timeout occurs.

```
select(nfds, readfds, writefds, exceptfds, timeout)
- nfds: Highest socket descriptor + 1
- readfds: Set of sockets to check for readable data
- writefds: Set of sockets to check for writable status
- exceptfds: Set of sockets to check for exceptions
- timeout: Time to wait before returning
Returns: Number of ready sockets, 0 if timeout, or SOCKET_ERROR
```

### 2. **Byte Order Conversion (Endianness)**

**Network Byte Order**: Big-endian (most significant byte first)  
**Host Byte Order**: Depends on CPU (usually little-endian on x86/x64)

Conversion Functions:
- **htons()** - Host TO Network Short (16-bit): `uint16_t htons(uint16_t hostshort)`
- **htonl()** - Host TO Network Long (32-bit): `uint32_t htonl(uint32_t hostlong)`
- **ntohs()** - Network TO Host Short (16-bit): `uint16_t ntohs(uint16_t netshort)`
- **ntohl()** - Network TO Host Long (32-bit): `uint32_t ntohl(uint32_t netlong)`

**Example**:
```cpp
// Port 8888 (0x22B8) in host byte order
// Becomes 0xB822 in network byte order
server_address.sin_port = htons(8888);
```

### 3. **fd_set (File Descriptor Set)**

A set data structure for managing socket descriptors.

Operations:
- **FD_ZERO(&set)** - Clear the set (all sockets removed)
- **FD_SET(socket, &set)** - Add a socket to the set
- **FD_CLR(socket, &set)** - Remove a socket from the set
- **FD_ISSET(socket, &set)** - Check if socket is in the set

### 4. **sockaddr_in Structure**

Contains an IPv4 socket address:
```cpp
struct sockaddr_in {
    short sin_family;           // AF_INET for IPv4
    unsigned short sin_port;    // Port number (network byte order - use htons())
    struct in_addr sin_addr;    // IP address (network byte order - use htonl() or inet_pton())
    char sin_zero[8];           // Padding (set to 0)
};
```

## Compilation

### Prerequisites
- **Windows OS** (XP or later)
- **Visual Studio** or **MinGW** compiler
- **Winsock2** library (built-in on Windows)

### Using Visual Studio (Command Line)

```bash
# Compile server
cl /o server.exe server.cpp ws2_32.lib

# Compile client
cl /o client.exe client.cpp ws2_32.lib
```

### Using MinGW (G++)

```bash
# Compile server
g++ -o server.exe server.cpp -lws2_32

# Compile client
g++ -o client.exe client.cpp -lws2_32
```

### Using Visual Studio IDE
1. Create a new C++ Console Application project
2. Add server.cpp and client.cpp to separate projects
3. Add ws2_32.lib to Linker > Input > Additional Dependencies
4. Build the solution

## Running the Application

### Terminal 1 - Start Server
```bash
server.exe
```

Output:
```
[SUCCESS] Winsock2 library initialized (Version: 2.2)
[SUCCESS] Server socket created successfully
[SUCCESS] Socket bound to address 0.0.0.0:8888
[SUCCESS] Server listening on port 8888 with backlog of 5
[INFO] Type 'quit' and press Enter anytime to shut down the server.
```

### Terminal 2 - Start Client
```bash
client.exe
```

Output:
```
[SUCCESS] Winsock2 library initialized (Version: 2.2)
[SUCCESS] Client socket created successfully
[INFO] Server address structure created for 127.0.0.1:8888

[INFO] Attempting to connect to server...
[SUCCESS] Connected to server at 127.0.0.1:8888
[INFO] Type 'exit' and press Enter anytime to close this client.

Enter message (or 'exit' to disconnect): Hello Server!
```

### Interact with Both

**Client sends message to server, server echoes it back:**

```
Server Output:
[INFO] New incoming connection detected...
[SUCCESS] Client connected from 127.0.0.1:52841
[INFO] Total clients connected: 1

[DATA RECEIVED] 12 bytes: Hello Server!
[ECHO SENT] 12 bytes echoed back to client

Client Output:
[SENT] 12 bytes sent to server
[RECEIVED] 12 bytes from server: Hello Server!

Enter message (or 'exit' to disconnect):
```

### Exit Server
Type `quit` in the server terminal and press Enter:
```
[INFO] 'quit' entered. Shutting down server gracefully...

[INFO] Closing all client connections...
[INFO] Closing listening socket...
[SUCCESS] Server shutdown complete
```

### Exit Client
Type `exit` in the client terminal and press Enter:
```
Enter message (or 'exit' to disconnect): exit
[INFO] exit command received. Disconnecting from server...

[INFO] Closing socket...
[INFO] Socket closed
[SUCCESS] Client shutdown complete
```

## Multiple Clients

You can run multiple client instances simultaneously:

**Terminal 2 - Client 1:**
```bash
client.exe
```

**Terminal 3 - Client 2:**
```bash
client.exe
```

**Terminal 4 - Client 3:**
```bash
client.exe
```

The server will handle all clients concurrently using select() multiplexing without threading. Each client receives individual echo responses.

## Important API Functions Explained

### WSAStartup()
Initializes the Winsock2 library.
```cpp
int WSAStartup(WORD wVersionRequested, LPWSADATA lpWSAData);
// wVersionRequested: MAKEWORD(2, 2) for Winsock 2.2
// lpWSAData: Pointer to WSADATA structure to receive details
// Returns: 0 on success, else error code
```

### socket()
Creates a socket.
```cpp
SOCKET socket(int af, int type, int protocol);
// af: AF_INET for IPv4
// type: SOCK_STREAM for TCP
// protocol: 0 for default
// Returns: Socket descriptor or INVALID_SOCKET on failure
```

### bind()
Associates socket with local address.
```cpp
int bind(SOCKET s, const struct sockaddr* name, int namelen);
// s: Socket to bind
// name: Pointer to sockaddr_in structure
// namelen: sizeof(sockaddr_in)
// Returns: 0 on success, SOCKET_ERROR on failure
```

### listen()
Marks socket as listening.
```cpp
int listen(SOCKET s, int backlog);
// s: Socket to mark as listening
// backlog: Max pending connections
// Returns: 0 on success, SOCKET_ERROR on failure
```

### accept()
Accepts incoming connection.
```cpp
SOCKET accept(SOCKET s, struct sockaddr* addr, int* addrlen);
// s: Listening socket
// addr: Pointer to structure receiving client address
// addrlen: Pointer to size of addr structure
// Returns: New socket for client or INVALID_SOCKET on failure
```

### connect()
Connects to remote server.
```cpp
int connect(SOCKET s, const struct sockaddr* name, int namelen);
// s: Socket to connect
// name: Pointer to server's sockaddr_in
// namelen: sizeof(sockaddr_in)
// Returns: 0 on success, SOCKET_ERROR on failure
```

### select()
Multiplexes I/O on multiple sockets.
```cpp
int select(int nfds, fd_set* readfds, fd_set* writefds,
           fd_set* exceptfds, struct timeval* timeout);
// nfds: Highest socket + 1 (ignored on Windows)
// readfds: Sockets to check for readable data
// writefds: Sockets to check for writable status
// exceptfds: Sockets to check for exceptions
// timeout: Wait duration
// Returns: Number of ready sockets, 0 if timeout, or SOCKET_ERROR
```

### recv()
Receives data from socket.
```cpp
int recv(SOCKET s, char* buf, int len, int flags);
// s: Socket to receive from
// buf: Buffer for received data
// len: Buffer size
// flags: 0 for standard receive
// Returns: Bytes received, 0 if closed, SOCKET_ERROR on error
```

### send()
Sends data through socket.
```cpp
int send(SOCKET s, const char* buf, int len, int flags);
// s: Socket to send through
// buf: Data to send
// len: Number of bytes
// flags: 0 for standard send
// Returns: Bytes sent or SOCKET_ERROR on error
```

### closesocket()
Closes a socket.
```cpp
int closesocket(SOCKET s);
// s: Socket to close
// Returns: 0 on success, SOCKET_ERROR on failure
```

### WSACleanup()
Cleans up Winsock2.
```cpp
int WSACleanup(void);
// Must be called once for each WSAStartup()
// Returns: 0 on success, SOCKET_ERROR on failure
```

## Timeout Implementation

Both server and client use `select()` with timeout to prevent hanging:

```cpp
fd_set read_fds;
timeval timeout;

FD_ZERO(&read_fds);
FD_SET(socket, &read_fds);

timeout.tv_sec = 5;      // 5 seconds
timeout.tv_usec = 0;     // 0 microseconds

int result = select(socket + 1, &read_fds, NULL, NULL, &timeout);
// Returns: >0 if data ready, 0 if timeout, SOCKET_ERROR if error
```

## Error Handling

All functions check return values:
```cpp
int result = recv(socket, buffer, BUFFER_SIZE, 0);
if (result == SOCKET_ERROR) {
    fprintf(stderr, "[ERROR] recv() failed with error: %d\n", WSAGetLastError());
    // Handle error...
}
```

`WSAGetLastError()` returns the last Windows Socket error code.

## Common Issues and Solutions

| Issue | Cause | Solution |
|-------|-------|----------|
| "Address already in use" | Port still in TIME_WAIT state | Wait 2-3 minutes or use SO_REUSEADDR |
| Client can't connect | Server not running or wrong port | Start server first, verify port number |
| Connection refused | Firewall blocking | Add exception to Windows Firewall |
| "WSAENOTCONN" (10057) | Socket not connected | Ensure connect() succeeded before using socket |
| "WSAEWOULDBLOCK" (10035) | Data not ready (non-blocking mode) | Check select() result before recv() |
| No output from server | Server waiting in select() | send() data from client to trigger output |

## Learning Resources

Key concepts to understand:
1. **Socket Programming Model** - Creation, Binding, Listening, Accepting, Connecting
2. **Multiplexing** - Using select() to handle multiple clients without threading
3. **Byte Order** - Network byte order vs. Host byte order, conversion functions
4. **Address Structures** - sockaddr_in and its fields
5. **Error Handling** - Checking return values and using WSAGetLastError()
6. **Graceful Shutdown** - Proper cleanup of sockets and Winsock2

## Performance Characteristics

- **Maximum Clients**: Currently hardcoded to 10 (can be increased)
- **Buffer Size**: 1024 bytes per message
- **select() Timeout**: 1 second (server), responsive to user input
- **Scalability**: select() can handle up to FD_SETSIZE sockets (usually 64 on Windows)

For higher performance with many clients, consider:
- **IOCP** (I/O Completion Ports) - Windows native, most efficient
- **WSAAsyncSelect** - Asynchronous notification model
- **Multi-threading** - Thread per client (simpler but resource-intensive)

## References

- [Winsock2 API Documentation](https://docs.microsoft.com/en-us/windows/win32/winsock/winsock-functions)
- [select() Function](https://docs.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-select)
- [Berkeley Sockets (BSD Socket API)](https://en.wikipedia.org/wiki/Berkeley_sockets)
- [Network Byte Order](https://en.wikipedia.org/wiki/Endianness#Networking)

## License

This is educational code. Feel free to use, modify, and learn from it.

## Author Notes

This implementation prioritizes **clarity and education** over performance. Every line is commented to help you understand:
- Why each API call is necessary
- What parameters mean and why we use those values
- How endianness conversion works
- How error handling should be implemented
- How to use select() for multiplexing

Use this as a foundation to build your own network applications!
