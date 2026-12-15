// Simulador del módulo Argos para la PC (hito 1): la misma lógica que la placa, con HAL virtual.
// Un proceso por módulo, es decir, por ADU (decisión 004). Se conecta por TCP.
//
// Uso: argos_sim [--tcp <puerto>] [--cajon <n>] [--adu <n>] [--rol-cajon] [--estado <archivo>]
//                [--crc-obligatorio]
//   --tcp        puerto TCP en 127.0.0.1 (por defecto 7001)
//   --cajon      cajón del módulo (1 a 32)
//   --adu        ADU que controla el módulo (1 a 6)
//   --rol-cajon  el módulo maneja además el cajón
//   --estado     archivo JSON que hace de NVS entre ejecuciones
//   --crc-obligatorio  rechaza las líneas sin sufijo *XXXX (protocolo_crc = true)

#include <hal_virtual.h>
#include <nucleo.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#include "transporte_tcp.h"
#include "version.h"

namespace {

struct Argumentos {
    int puerto = 7001;
    int cajon = 0;  // 0 = no se pasó: se conserva lo que haya en el almacén
    int adu = 0;
    bool rol_cajon = false;
    bool crc_obligatorio = false;
    std::string estado;
};

void uso() {
    std::fprintf(stderr,
                 "Uso: argos_sim [--tcp <puerto>] [--cajon <n>] [--adu <n>] [--rol-cajon] "
                 "[--estado <archivo>] [--crc-obligatorio]\n");
}

bool enRango(int valor, int minimo, int maximo) {
    return valor >= minimo && valor <= maximo;
}

bool leerArgumentos(int argc, char** argv, Argumentos& args) {
    for (int i = 1; i < argc; ++i) {
        const char* a = argv[i];
        const bool hay_valor = i + 1 < argc;
        if (std::strcmp(a, "--tcp") == 0 && hay_valor) {
            args.puerto = std::atoi(argv[++i]);
        } else if (std::strcmp(a, "--cajon") == 0 && hay_valor) {
            args.cajon = std::atoi(argv[++i]);
        } else if (std::strcmp(a, "--adu") == 0 && hay_valor) {
            args.adu = std::atoi(argv[++i]);
        } else if (std::strcmp(a, "--rol-cajon") == 0) {
            args.rol_cajon = true;
        } else if (std::strcmp(a, "--estado") == 0 && hay_valor) {
            args.estado = argv[++i];
        } else if (std::strcmp(a, "--crc-obligatorio") == 0) {
            args.crc_obligatorio = true;
        } else {
            return false;
        }
    }
    return enRango(args.puerto, 1, 65535) && (args.cajon == 0 || enRango(args.cajon, 1, 32)) &&
           (args.adu == 0 || enRango(args.adu, 1, 6));
}

}  // namespace

int main(int argc, char** argv) {
    Argumentos args;
    if (!leerArgumentos(argc, argv, args)) {
        uso();
        return 2;
    }

    argos::hal_virtual::RelojVirtual reloj;
    argos::hal_virtual::AlmacenVirtual almacen(args.estado);
    argos::hal_virtual::SistemaVirtual sistema;
    argos::sim::TransporteTcp transporte;

    // La dirección del módulo vive en el almacén, como en la NVS de la placa. La configuración
    // completa (config.leer/escribir) llega en el plan 04.
    if (args.cajon != 0) {
        almacen.escribirEntero("cajon", args.cajon);
    }
    if (args.adu != 0) {
        almacen.escribirEntero("adu", args.adu);
        almacen.escribirEntero("rol_cajon", args.rol_cajon ? 1 : 0);
    }

    if (!transporte.escuchar(static_cast<uint16_t>(args.puerto))) {
        std::fprintf(stderr, "No se pudo abrir el puerto TCP %d\n", args.puerto);
        return 1;
    }

    argos::hal::Hal hal{reloj, transporte, almacen, sistema};
    argos::ConfigNucleo config;
    config.crc_obligatorio = args.crc_obligatorio;
    argos::Nucleo nucleo(hal, config);
    // Sin cliente conectado, modulo.arranque queda en la salida y se envía al conectarse.
    nucleo.iniciar();
    std::fprintf(stderr, "simulador listo en puerto %d (fw %s, cajon %d, adu %d%s%s)\n", args.puerto,
                 ARGOS_FW_VERSION, static_cast<int>(nucleo.cajon()), static_cast<int>(nucleo.adu()),
                 nucleo.rolCajon() ? ", rol de cajon" : "",
                 args.crc_obligatorio ? ", CRC obligatorio" : "");

    const auto inicio = std::chrono::steady_clock::now();
    for (;;) {
        const auto transcurrido = std::chrono::steady_clock::now() - inicio;
        reloj.fijar(static_cast<uint32_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(transcurrido).count()));
        transporte.atender();
        nucleo.tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
