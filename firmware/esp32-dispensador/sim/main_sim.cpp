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
//
// Canal de control (fallas y entradas simuladas): TCP en <puerto> + 1000, una línea de texto por
// orden, responde una línea "ok ..." o "error ...". La consola lo usa con `sim <orden> k=v`.
//   falla.desconexion seg=<n>   corta la conexión del protocolo n segundos; el núcleo sigue
//   prueba n=<n>                genera n eventos `prueba` (origen "sim")
//   prueba.auto ms=<t> | off    un evento `prueba` cada t ms
//   ayuda

#include <hal_virtual.h>
#include <nucleo.h>

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <thread>

#include "transporte_tcp.h"
#include "version.h"

namespace {

constexpr int PUERTO_CONTROL_DESPLAZAMIENTO = 1000;

// Estado de las fallas y entradas que maneja el canal de control.
struct Control {
    argos::sim::TransporteTcp canal;
    std::string linea;
    uint32_t desconexion_hasta_ms = 0;  // 0 = sin falla de desconexión
    uint32_t prueba_auto_ms = 0;         // 0 = apagado
    uint32_t proxima_prueba_ms = 0;
};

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

// Interpreta una orden del canal de control y devuelve la respuesta (sin '\n').
std::string ordenControl(const std::string& linea, Control& control, argos::Nucleo& nucleo,
                         argos::sim::TransporteTcp& protocolo, uint32_t ahora_ms) {
    std::istringstream entrada(linea);
    std::string orden;
    entrada >> orden;
    std::map<std::string, std::string> parametros;
    for (std::string palabra; entrada >> palabra;) {
        const size_t igual = palabra.find('=');
        if (igual == std::string::npos) {
            parametros[palabra] = "";
        } else {
            parametros[palabra.substr(0, igual)] = palabra.substr(igual + 1);
        }
    }
    auto entero = [&](const char* clave, int& valor) {
        auto it = parametros.find(clave);
        if (it == parametros.end()) return false;
        valor = std::atoi(it->second.c_str());
        return true;
    };

    int valor = 0;
    if (orden == "falla.desconexion") {
        if (!entero("seg", valor) || valor < 1 || valor > 3600) return "error: falta seg=<1..3600>";
        control.desconexion_hasta_ms = ahora_ms + static_cast<uint32_t>(valor) * 1000;
        protocolo.rechazar(true);
        return "ok: conexion cortada " + std::to_string(valor) + " s";
    }
    if (orden == "prueba") {
        if (!entero("n", valor) || valor < 1 || valor > 1000) return "error: falta n=<1..1000>";
        for (int i = 0; i < valor; ++i) nucleo.eventoPrueba("sim");
        return "ok: " + std::to_string(valor) + " eventos prueba";
    }
    if (orden == "prueba.auto") {
        if (parametros.count("off")) {
            control.prueba_auto_ms = 0;
            return "ok: prueba.auto apagado";
        }
        if (!entero("ms", valor) || valor < 10) return "error: falta ms=<10 o mas> u off";
        control.prueba_auto_ms = static_cast<uint32_t>(valor);
        control.proxima_prueba_ms = ahora_ms + control.prueba_auto_ms;
        return "ok: un evento prueba cada " + std::to_string(valor) + " ms";
    }
    if (orden == "ayuda" || orden.empty()) {
        return "ok: falla.desconexion seg=<n> | prueba n=<n> | prueba.auto ms=<t>|off";
    }
    return "error: orden desconocida '" + orden + "' (ver ayuda)";
}

// Lee el canal de control, ejecuta las órdenes y aplica las fallas que dependen del tiempo.
void atenderControl(Control& control, argos::Nucleo& nucleo, argos::sim::TransporteTcp& protocolo,
                    uint32_t ahora_ms) {
    control.canal.atender();
    uint8_t bloque[256];
    while (control.canal.disponibles() > 0) {
        const size_t leidos = control.canal.leer(bloque, sizeof(bloque));
        if (leidos == 0) break;
        for (size_t i = 0; i < leidos; ++i) {
            const char c = static_cast<char>(bloque[i]);
            if (c == '\r') continue;
            if (c != '\n') {
                if (control.linea.size() < 512) control.linea += c;
                continue;
            }
            const std::string respuesta =
                ordenControl(control.linea, control, nucleo, protocolo, ahora_ms) + "\n";
            std::fprintf(stderr, "control: %s -> %s", control.linea.c_str(), respuesta.c_str());
            control.canal.escribir(reinterpret_cast<const uint8_t*>(respuesta.data()), respuesta.size());
            control.linea.clear();
        }
    }

    if (control.desconexion_hasta_ms != 0 && ahora_ms >= control.desconexion_hasta_ms) {
        control.desconexion_hasta_ms = 0;
        protocolo.rechazar(false);
        std::fprintf(stderr, "control: fin de falla.desconexion\n");
    }
    if (control.prueba_auto_ms != 0 && ahora_ms >= control.proxima_prueba_ms) {
        nucleo.eventoPrueba("sim");
        control.proxima_prueba_ms = ahora_ms + control.prueba_auto_ms;
    }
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

    Control control;
    const int puerto_control = args.puerto + PUERTO_CONTROL_DESPLAZAMIENTO;
    if (puerto_control > 65535 || !control.canal.escuchar(static_cast<uint16_t>(puerto_control))) {
        std::fprintf(stderr, "No se pudo abrir el puerto de control TCP %d\n", puerto_control);
        return 1;
    }

    argos::hal::Hal hal{reloj, transporte, almacen, sistema};
    argos::ConfigNucleo config;
    config.crc_obligatorio = args.crc_obligatorio;
    argos::Nucleo nucleo(hal, config);
    // Sin cliente conectado, modulo.arranque queda en la salida y se envía al conectarse.
    nucleo.iniciar();
    std::fprintf(stderr, "simulador listo en puerto %d, control %d (fw %s, cajon %d, adu %d%s%s)\n",
                 args.puerto, puerto_control, ARGOS_FW_VERSION, static_cast<int>(nucleo.cajon()), static_cast<int>(nucleo.adu()),
                 nucleo.rolCajon() ? ", rol de cajon" : "",
                 args.crc_obligatorio ? ", CRC obligatorio" : "");

    const auto inicio = std::chrono::steady_clock::now();
    for (;;) {
        const auto transcurrido = std::chrono::steady_clock::now() - inicio;
        reloj.fijar(static_cast<uint32_t>(
            std::chrono::duration_cast<std::chrono::milliseconds>(transcurrido).count()));
        atenderControl(control, nucleo, transporte, reloj.ms());
        transporte.atender();
        nucleo.tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
}
