// Pruebas del plan 02 (protocolo): CRC, framing NDJSON, despacho, `ping` y `modulo.arranque`.
#include <ArduinoJson.h>
#include <hal_virtual.h>
#include <nucleo.h>
#include <protocolo/marco.h>
#include <unity.h>

#include <string>
#include <vector>

using argos::Nucleo;
using argos::hal_virtual::AlmacenVirtual;
using argos::hal_virtual::RelojVirtual;
using argos::hal_virtual::SistemaVirtual;
using argos::hal_virtual::TransporteMemoria;
namespace protocolo = argos::protocolo;

namespace {

// Un módulo virtual completo. El almacén se pasa aparte para simular reinicios.
struct Modulo {
    explicit Modulo(AlmacenVirtual& almacen, argos::ConfigNucleo config = {})
        : hal{reloj, transporte, almacen, sistema}, nucleo(hal, config) {}

    RelojVirtual reloj;
    TransporteMemoria transporte;
    SistemaVirtual sistema;
    argos::hal::Hal hal;
    Nucleo nucleo;
};

// Separa la salida en líneas, verifica el CRC de cada una y devuelve los JSON.
std::vector<JsonDocument> mensajes(const std::string& salida) {
    std::vector<JsonDocument> resultado;
    size_t inicio = 0;
    while (inicio < salida.size()) {
        const size_t fin = salida.find('\n', inicio);
        TEST_ASSERT_TRUE_MESSAGE(fin != std::string::npos, "línea sin '\\n'");
        const std::string linea = salida.substr(inicio, fin - inicio);
        size_t largo_json = 0;
        TEST_ASSERT_TRUE_MESSAGE(protocolo::verificarMarco(linea.data(), linea.size(), true, largo_json),
                                 "la salida debe llevar un CRC válido");
        JsonDocument doc;
        TEST_ASSERT_FALSE(deserializeJson(doc, linea.data(), largo_json));
        resultado.push_back(doc);
        inicio = fin + 1;
    }
    return resultado;
}

// Arranca el módulo y descarta el evento de arranque.
void arrancar(Modulo& m) {
    m.nucleo.iniciar();
    m.nucleo.tick();
    m.transporte.tomarSalida();
}

std::vector<JsonDocument> enviarYLeer(Modulo& m, const std::string& bytes) {
    m.transporte.recibir(bytes);
    m.nucleo.tick();
    return mensajes(m.transporte.tomarSalida());
}

}  // namespace

void setUp() {}
void tearDown() {}

// ---- CRC y marco ----

void test_crc_vector_estandar() {
    const std::string datos = "123456789";
    TEST_ASSERT_EQUAL_HEX16(0x29B1, protocolo::crc16(reinterpret_cast<const uint8_t*>(datos.data()),
                                                     datos.size()));
}

void test_crc_vector_del_protocolo() {
    const std::string datos = R"({"op":"a1","cmd":"ping","cajon":1})";
    TEST_ASSERT_EQUAL_HEX16(0x39FB, protocolo::crc16(reinterpret_cast<const uint8_t*>(datos.data()),
                                                     datos.size()));
    TEST_ASSERT_EQUAL_STRING(R"({"op":"a1","cmd":"ping","cajon":1}*39FB)"
                             "\n",
                             protocolo::conSufijo(datos).c_str());
}

void test_marco_sufijo_valido_malo_y_ausente() {
    size_t largo_json = 0;
    const std::string bueno = R"({"op":"a1","cmd":"ping","cajon":1}*39FB)";
    const std::string minusculas = R"({"op":"a1","cmd":"ping","cajon":1}*39fb)";
    const std::string malo = R"({"op":"a1","cmd":"ping","cajon":1}*0000)";
    const std::string sin = R"({"op":"a1","cmd":"ping","cajon":1})";

    TEST_ASSERT_TRUE(protocolo::verificarMarco(bueno.data(), bueno.size(), true, largo_json));
    TEST_ASSERT_EQUAL(sin.size(), largo_json);
    TEST_ASSERT_TRUE(protocolo::verificarMarco(minusculas.data(), minusculas.size(), true, largo_json));
    TEST_ASSERT_FALSE(protocolo::verificarMarco(malo.data(), malo.size(), false, largo_json));
    TEST_ASSERT_TRUE(protocolo::verificarMarco(sin.data(), sin.size(), false, largo_json));
    TEST_ASSERT_FALSE(protocolo::verificarMarco(sin.data(), sin.size(), true, largo_json));
}

// ---- Arranque ----

void test_arranque_emite_evento_y_sube_arranque_id() {
    AlmacenVirtual almacen;
    {
        Modulo m(almacen);
        m.nucleo.iniciar();
        m.nucleo.tick();
        auto salida = mensajes(m.transporte.tomarSalida());
        TEST_ASSERT_EQUAL(1, salida.size());
        TEST_ASSERT_EQUAL_STRING("modulo.arranque", salida[0]["evento"]);
        TEST_ASSERT_EQUAL_STRING("encendido", salida[0]["causa"]);
        TEST_ASSERT_EQUAL(1, salida[0]["arranque_id"].as<int>());
        TEST_ASSERT_EQUAL(1, salida[0]["seq"].as<int>());
        TEST_ASSERT_TRUE(salida[0]["t_ms"].is<uint32_t>());
        TEST_ASSERT_TRUE(salida[0]["version"].is<const char*>());
    }
    // "Reinicio" por watchdog con la misma NVS.
    Modulo m(almacen);
    m.sistema.fijarCausa(argos::hal::CausaArranque::watchdog);
    m.nucleo.iniciar();
    m.nucleo.tick();
    auto salida = mensajes(m.transporte.tomarSalida());
    TEST_ASSERT_EQUAL_STRING("watchdog", salida[0]["causa"]);
    TEST_ASSERT_EQUAL(2, salida[0]["arranque_id"].as<int>());
}

void test_direccion_se_lee_del_almacen() {
    AlmacenVirtual almacen;
    almacen.escribirEntero("cajon", 2);
    almacen.escribirEntero("adu", 3);
    almacen.escribirEntero("rol_cajon", 0);
    Modulo m(almacen);
    arrancar(m);

    auto salida = enviarYLeer(m, "{\"op\":\"p1\",\"cmd\":\"ping\",\"cajon\":2}\n");
    TEST_ASSERT_EQUAL(1, salida.size());
    TEST_ASSERT_EQUAL(2, salida[0]["cajon"].as<int>());
    TEST_ASSERT_EQUAL(3, salida[0]["adu"].as<int>());
    TEST_ASSERT_FALSE(salida[0]["rol_cajon"].as<bool>());
}

// ---- ping ----

void test_ping_responde_campos_completos() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);
    m.reloj.fijar(88123);

    auto salida = enviarYLeer(m, "{\"op\":\"p1\",\"cmd\":\"ping\",\"cajon\":1}\n");
    TEST_ASSERT_EQUAL(1, salida.size());
    JsonDocument& r = salida[0];
    TEST_ASSERT_EQUAL_STRING("p1", r["op"]);
    TEST_ASSERT_EQUAL(1, r["cajon"].as<int>());
    TEST_ASSERT_EQUAL(1, r["adu"].as<int>());
    TEST_ASSERT_TRUE(r["rol_cajon"].as<bool>());
    TEST_ASSERT_EQUAL_STRING("ok", r["estado"]);
    TEST_ASSERT_EQUAL_STRING("0.2", r["protocolo"]);
    TEST_ASSERT_TRUE(r["fw"].is<const char*>());
    TEST_ASSERT_TRUE(r["compilado"].is<const char*>());
    TEST_ASSERT_EQUAL_UINT32(88123, r["encendido_ms"].as<uint32_t>());
    TEST_ASSERT_EQUAL(1, r["arranque_id"].as<int>());
    TEST_ASSERT_EQUAL(1, r["eventos_sin_ack"].as<int>());  // modulo.arranque sin confirmar
    TEST_ASSERT_EQUAL(256, r["cola_max"].as<int>());
}

void test_ping_con_crc_y_con_cajon_cero() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);

    auto salida = enviarYLeer(m, "{\"op\":\"a1\",\"cmd\":\"ping\",\"cajon\":1}*39FB\n");
    TEST_ASSERT_EQUAL(1, salida.size());
    TEST_ASSERT_EQUAL_STRING("a1", salida[0]["op"]);

    // cajon 0: identificación de un módulo nuevo; responde con su cajón real.
    salida = enviarYLeer(m, "{\"op\":\"id\",\"cmd\":\"ping\",\"cajon\":0}\n");
    TEST_ASSERT_EQUAL(1, salida.size());
    TEST_ASSERT_EQUAL(1, salida[0]["cajon"].as<int>());
}

// ---- Framing ----

void test_linea_partida_en_dos_lecturas() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);

    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "{\"op\":\"p1\",\"cmd\":").size());
    auto salida = enviarYLeer(m, "\"ping\",\"cajon\":1}\r\n");
    TEST_ASSERT_EQUAL(1, salida.size());
    TEST_ASSERT_EQUAL_STRING("p1", salida[0]["op"]);
}

void test_dos_lineas_en_una_lectura() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);

    auto salida = enviarYLeer(m,
                              "{\"op\":\"p1\",\"cmd\":\"ping\",\"cajon\":1}\n"
                              "{\"op\":\"p2\",\"cmd\":\"ping\",\"cajon\":1}\n");
    TEST_ASSERT_EQUAL(2, salida.size());
    TEST_ASSERT_EQUAL_STRING("p1", salida[0]["op"]);
    TEST_ASSERT_EQUAL_STRING("p2", salida[1]["op"]);
}

void test_linea_de_3000_bytes_se_descarta_y_resincroniza() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);

    std::string larga(3000, 'x');
    larga += "\n{\"op\":\"p1\",\"cmd\":\"ping\",\"cajon\":1}\n";
    m.transporte.recibir(larga);
    for (int i = 0; i < 10; ++i) {
        m.nucleo.tick();  // 512 bytes por tick
    }
    auto salida = mensajes(m.transporte.tomarSalida());
    TEST_ASSERT_EQUAL(1, salida.size());
    TEST_ASSERT_EQUAL_STRING("p1", salida[0]["op"]);
    TEST_ASSERT_EQUAL_UINT32(1, m.nucleo.lineasDescartadas());
}

void test_lineas_invalidas_se_descartan_en_silencio() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);

    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "{\"op\":\"x2\",\"cmd\":\"ping\",\"cajon\":1}*0000\n").size());
    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "{\"op\":\"x3\",\"cmd\":\"ping\"\n").size());
    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "[1,2,3]\n").size());
    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "{\"cmd\":\"ping\",\"cajon\":1}\n").size());
    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "{\"op\":\"" + std::string(33, 'a') +
                                            "\",\"cmd\":\"ping\",\"cajon\":1}\n")
                             .size());
    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "\n").size());  // vacía: no cuenta
    TEST_ASSERT_EQUAL_UINT32(5, m.nucleo.lineasDescartadas());

    // Sigue vivo.
    TEST_ASSERT_EQUAL(1, enviarYLeer(m, "{\"op\":\"p1\",\"cmd\":\"ping\",\"cajon\":1}\n").size());
}

void test_crc_obligatorio_rechaza_lineas_sin_sufijo() {
    AlmacenVirtual almacen;
    argos::ConfigNucleo config;
    config.crc_obligatorio = true;
    Modulo m(almacen, config);
    arrancar(m);

    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "{\"op\":\"a1\",\"cmd\":\"ping\",\"cajon\":1}\n").size());
    TEST_ASSERT_EQUAL(1, enviarYLeer(m, "{\"op\":\"a1\",\"cmd\":\"ping\",\"cajon\":1}*39FB\n").size());
}

// ---- Validación y despacho ----

void test_otro_cajon_se_ignora() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);

    TEST_ASSERT_EQUAL(0, enviarYLeer(m, "{\"op\":\"x5\",\"cmd\":\"ping\",\"cajon\":7}\n").size());
    TEST_ASSERT_EQUAL_UINT32(0, m.nucleo.lineasDescartadas());
}

void test_orden_desconocida() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);

    auto salida = enviarYLeer(m, "{\"op\":\"x4\",\"cmd\":\"volar\",\"cajon\":1}\n");
    TEST_ASSERT_EQUAL(1, salida.size());
    TEST_ASSERT_EQUAL_STRING("x4", salida[0]["op"]);
    TEST_ASSERT_EQUAL_STRING("error", salida[0]["estado"]);
    TEST_ASSERT_EQUAL_STRING("orden_desconocida", salida[0]["motivo"]);
}

void test_parametros_invalidos_con_op_legible() {
    AlmacenVirtual almacen;
    Modulo m(almacen);
    arrancar(m);

    auto salida = enviarYLeer(m, "{\"op\":\"x6\",\"cmd\":\"ping\"}\n");
    TEST_ASSERT_EQUAL_STRING("parametro_invalido", salida[0]["motivo"]);
    TEST_ASSERT_EQUAL_STRING("cajon", salida[0]["clave"]);

    salida = enviarYLeer(m, "{\"op\":\"x7\",\"cajon\":1}\n");
    TEST_ASSERT_EQUAL_STRING("parametro_invalido", salida[0]["motivo"]);
    TEST_ASSERT_EQUAL_STRING("cmd", salida[0]["clave"]);

    salida = enviarYLeer(m, "{\"op\":\"x8\",\"cmd\":\"ping\",\"cajon\":\"uno\"}\n");
    TEST_ASSERT_EQUAL_STRING("cajon", salida[0]["clave"]);
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_crc_vector_estandar);
    RUN_TEST(test_crc_vector_del_protocolo);
    RUN_TEST(test_marco_sufijo_valido_malo_y_ausente);
    RUN_TEST(test_arranque_emite_evento_y_sube_arranque_id);
    RUN_TEST(test_direccion_se_lee_del_almacen);
    RUN_TEST(test_ping_responde_campos_completos);
    RUN_TEST(test_ping_con_crc_y_con_cajon_cero);
    RUN_TEST(test_linea_partida_en_dos_lecturas);
    RUN_TEST(test_dos_lineas_en_una_lectura);
    RUN_TEST(test_linea_de_3000_bytes_se_descarta_y_resincroniza);
    RUN_TEST(test_lineas_invalidas_se_descartan_en_silencio);
    RUN_TEST(test_crc_obligatorio_rechaza_lineas_sin_sufijo);
    RUN_TEST(test_otro_cajon_se_ignora);
    RUN_TEST(test_orden_desconocida);
    RUN_TEST(test_parametros_invalidos_con_op_legible);
    return UNITY_END();
}
