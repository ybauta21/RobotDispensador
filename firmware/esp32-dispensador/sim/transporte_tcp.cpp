#include "transporte_tcp.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using largo_socket = int;
#define CERRAR_SOCKET closesocket
#define SOCKET_INVALIDO static_cast<intptr_t>(INVALID_SOCKET)
#define SIN_SENAL 0
static bool sinDatosPorAhora() { return WSAGetLastError() == WSAEWOULDBLOCK; }
static void noBloqueante(intptr_t s) {
    u_long si = 1;
    ioctlsocket(static_cast<SOCKET>(s), FIONBIO, &si);
}
#else
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
using largo_socket = socklen_t;
#define CERRAR_SOCKET close
#define SOCKET_INVALIDO static_cast<intptr_t>(-1)
#define SIN_SENAL MSG_NOSIGNAL  // un cliente que cerró no debe matar el proceso con SIGPIPE
static bool sinDatosPorAhora() { return errno == EAGAIN || errno == EWOULDBLOCK; }
static void noBloqueante(intptr_t s) {
    const int fd = static_cast<int>(s);
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK);
}
#endif

namespace argos {
namespace sim {

TransporteTcp::TransporteTcp() : servidor_(SOCKET_INVALIDO), cliente_(SOCKET_INVALIDO) {
#ifdef _WIN32
    WSADATA datos;
    WSAStartup(MAKEWORD(2, 2), &datos);
#endif
}

TransporteTcp::~TransporteTcp() {
    cerrarCliente();
    if (servidor_ != SOCKET_INVALIDO) {
        CERRAR_SOCKET(servidor_);
    }
#ifdef _WIN32
    WSACleanup();
#endif
}

bool TransporteTcp::escuchar(uint16_t puerto) {
    servidor_ = static_cast<intptr_t>(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    if (servidor_ == SOCKET_INVALIDO) {
        return false;
    }
    int si = 1;
    setsockopt(servidor_, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const char*>(&si), sizeof(si));

    sockaddr_in direccion{};
    direccion.sin_family = AF_INET;
    direccion.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    direccion.sin_port = htons(puerto);
    if (bind(servidor_, reinterpret_cast<sockaddr*>(&direccion), sizeof(direccion)) != 0 ||
        listen(servidor_, 1) != 0) {
        CERRAR_SOCKET(servidor_);
        servidor_ = SOCKET_INVALIDO;
        return false;
    }
    noBloqueante(servidor_);
    return true;
}

void TransporteTcp::atender() {
    sockaddr_in direccion{};
    largo_socket largo = sizeof(direccion);
    const intptr_t nuevo =
        static_cast<intptr_t>(accept(servidor_, reinterpret_cast<sockaddr*>(&direccion), &largo));
    if (nuevo == SOCKET_INVALIDO) {
        return;
    }
    cerrarCliente();
    if (rechazando_) {
        CERRAR_SOCKET(nuevo);
        return;
    }
    cliente_ = nuevo;
    noBloqueante(cliente_);
    int si = 1;
    setsockopt(cliente_, IPPROTO_TCP, TCP_NODELAY, reinterpret_cast<const char*>(&si), sizeof(si));
}

void TransporteTcp::rechazar(bool si) {
    rechazando_ = si;
    if (si) {
        cerrarCliente();
    }
}

bool TransporteTcp::conectado() const {
    return cliente_ != SOCKET_INVALIDO;
}

size_t TransporteTcp::disponibles() {
    if (!conectado()) {
        return 0;
    }
#ifdef _WIN32
    u_long cantidad = 0;
    ioctlsocket(static_cast<SOCKET>(cliente_), FIONREAD, &cantidad);
#else
    int cantidad = 0;
    ioctl(static_cast<int>(cliente_), FIONREAD, &cantidad);
#endif
    if (cantidad > 0) {
        return static_cast<size_t>(cantidad);
    }
    // Sin datos: se detecta si el cliente cerró la conexión.
    char prueba;
    const int r = recv(cliente_, &prueba, 1, MSG_PEEK);
    if (r == 0 || (r < 0 && !sinDatosPorAhora())) {
        cerrarCliente();
    }
    return 0;
}

size_t TransporteTcp::leer(uint8_t* destino, size_t max) {
    if (!conectado()) {
        return 0;
    }
    const int r = recv(cliente_, reinterpret_cast<char*>(destino), static_cast<int>(max), 0);
    if (r > 0) {
        return static_cast<size_t>(r);
    }
    if (r == 0 || !sinDatosPorAhora()) {
        cerrarCliente();
    }
    return 0;
}

size_t TransporteTcp::espacioEscritura() {
    return conectado() ? 4096 : 0;
}

size_t TransporteTcp::escribir(const uint8_t* datos, size_t n) {
    if (!conectado()) {
        return 0;
    }
    const int r = send(cliente_, reinterpret_cast<const char*>(datos), static_cast<int>(n), SIN_SENAL);
    if (r > 0) {
        return static_cast<size_t>(r);
    }
    if (!sinDatosPorAhora()) {
        cerrarCliente();
    }
    return 0;
}

void TransporteTcp::cerrarCliente() {
    if (cliente_ != SOCKET_INVALIDO) {
        CERRAR_SOCKET(cliente_);
        cliente_ = SOCKET_INVALIDO;
    }
}

}  // namespace sim
}  // namespace argos
