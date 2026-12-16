// Pruebas del plan 03: cola de eventos, `eventos.ack`, `eventos.pendientes` y desborde.
// Requieren -DARGOS_PRUEBAS (servicio.evento_prueba), que el entorno native define.
#include <ArduinoJson.h>
#include <eventos/cola.h>
#include <hal_virtual.h>
#include <nucleo.h>
#include <protocolo/marco.h>
#include <unity.h>

#include <string>
#include <vector>

using argos::Nucleo;
using argos::eventos::Cola;
using argos::hal_virtual::AlmacenVirtual;
using argos::hal_virtual::RelojVirtual;
using argos::hal_virtual::SistemaVirtual;
using argos::hal_virtual::TransporteMemoria;
namespace protocolo = argos::protocolo;

namespace {

struct Modulo {
    Modulo() : hal{reloj, transporte, almacen, sistema}, nucleo(hal) {}

    RelojVirtual reloj;
    TransporteMemoria transporte;
    AlmacenVirtual almacen;
    SistemaVirtual sistema;
    argos::hal::Hal hal;
    Nucleo nucleo;
};

std::vector<JsonDocument> mensajes(const std::string& salida) {
    std::vector<JsonDocument> resultado;
    size_t inicio = 0;
    while (inicio < salida.size()) {
        const size_t fin = salida.find('\n', inicio);
        TEST_ASSERT_TRUE_MESSAGE(fin != std::string::npos, "línea sin '\\n'");
        size_t largo_json = 0;
        TEST_ASSERT_TRUE(protocolo::verificarMarco(salida.data() + inicio, fin - inicio, true, largo_json));
        JsonDocument doc;
        TEST_ASSERT_FALSE(deserializeJson(doc, salida.data() + inicio, largo_json));
        resultado.push_back(doc);
        inicio = fin + 1;
    }
    return resultado;
}

// Manda una orden y junta todo lo que sale hasta que el módulo deja de escribir.
std::vector<JsonDocument> ordenYLeerTodo(Modulo& m, const std::string& orden) {
    m.transporte.recibir(orden + "\n");
    std::string salida;
    for (int i = 0; i < 1000; ++i) {
        m.nucleo.tick();
        const std::string parte = m.transporte.tomarSalida();
        if (parte.empty() && i > 0) {
            break;
        }
        salida += parte;
    }
    return mensajes(salida);
}

// Arranca y confirma `modulo.arranque` (seq 1): la cola queda vacía.
void arrancarYConfirmar(Modulo& m) {
    m.nucleo.iniciar();
    m.nucleo.tick();
    m.transporte.tomarSalida();
    ordenYLeerTodo(m, R"({"op":"k0","cmd":"eventos.ack","cajon":1,"hasta_seq":1})");
    TEST_ASSERT_EQUAL_UINT32(0, m.nucleo.eventosSinAck());
}

std::vector<JsonDocument> soloEventos(const std::vector<JsonDocument>& salida) {
    std::vector<JsonDocument> eventos;
    for (const JsonDocument& d : salida) {
        if (d["evento"].is<const char*>()) eventos.push_back(d);
    }
    return eventos;
}

}  // namespace

void setUp() {}
void tearDown() {}

void test_arranque_queda_en_la_cola_con_seq_1() {
    Modulo m;
    m.nucleo.iniciar();
    m.nucleo.tick();
    m.transporte.tomarSalida();
    TEST_ASSERT_EQUAL_UINT32(1, m.nucleo.eventosSinAck());

    auto salida = ordenYLeerTodo(m, R"({"op":"q1","cmd":"eventos.pendientes","cajon":1})");
    TEST_ASSERT_EQUAL(2, salida.size());
    TEST_ASSERT_EQUAL_STRING("q1", salida[0]["op"]);
    TEST_ASSERT_EQUAL(1, salida[0]["cantidad"].as<int>());
    TEST_ASSERT_EQUAL(1, salida[0]["arranque_id"].as<int>());
    TEST_ASSERT_EQUAL_STRING("modulo.arranque", salida[1]["evento"]);
    TEST_ASSERT_EQUAL(1, salida[1]["seq"].as<int>());
}

void test_emitir_10_confirmar_5_y_pedir_pendientes() {
    Modulo m;
    arrancarYConfirmar(m);

    auto salida = ordenYLeerTodo(m, R"({"op":"e1","cmd":"servicio.evento_prueba","cajon":1,"n":10})");
    TEST_ASSERT_EQUAL_STRING("ok", salida[0]["estado"]);
    auto eventos = soloEventos(salida);
    TEST_ASSERT_EQUAL(10, eventos.size());
    for (size_t i = 0; i < eventos.size(); ++i) {
        TEST_ASSERT_EQUAL_STRING("prueba", eventos[i]["evento"]);
        TEST_ASSERT_EQUAL(2 + i, eventos[i]["seq"].as<int>());  // seq 1 fue modulo.arranque
    }

    // Confirma los 5 primeros (seq 2 a 6).
    salida = ordenYLeerTodo(m, R"({"op":"k1","cmd":"eventos.ack","cajon":1,"hasta_seq":6})");
    TEST_ASSERT_EQUAL(1, salida.size());
    TEST_ASSERT_EQUAL_STRING("ok", salida[0]["estado"]);
    TEST_ASSERT_EQUAL(5, salida[0]["sin_ack"].as<int>());

    salida = ordenYLeerTodo(m, R"({"op":"q1","cmd":"eventos.pendientes","cajon":1})");
    TEST_ASSERT_EQUAL(5, salida[0]["cantidad"].as<int>());
    eventos = soloEventos(salida);
    TEST_ASSERT_EQUAL(5, eventos.size());
    for (size_t i = 0; i < eventos.size(); ++i) {
        TEST_ASSERT_EQUAL(7 + i, eventos[i]["seq"].as<int>());  // seq original
    }

    // ping informa lo que falta confirmar.
    salida = ordenYLeerTodo(m, R"({"op":"p1","cmd":"ping","cajon":1})");
    TEST_ASSERT_EQUAL(5, salida[0]["eventos_sin_ack"].as<int>());
}

void test_desborde_con_300_eventos() {
    Modulo m;
    arrancarYConfirmar(m);

    // 300 eventos `prueba` (seq 2 a 301). Entran 256: se descartan 44 (seq 2 a 45). El evento
    // `eventos.perdidos` (seq 302) necesita un lugar: se descarta uno más y lo cuenta.
    ordenYLeerTodo(m, R"({"op":"e1","cmd":"servicio.evento_prueba","cajon":1,"n":300})");
    TEST_ASSERT_EQUAL_UINT32(Cola::CAPACIDAD, m.nucleo.eventosSinAck());

    auto salida = ordenYLeerTodo(m, R"({"op":"q1","cmd":"eventos.pendientes","cajon":1})");
    TEST_ASSERT_EQUAL(256, salida[0]["cantidad"].as<int>());
    auto eventos = soloEventos(salida);
    TEST_ASSERT_EQUAL(256, eventos.size());
    TEST_ASSERT_EQUAL(47, eventos.front()["seq"].as<int>());
    TEST_ASSERT_EQUAL(301, eventos[254]["seq"].as<int>());
    TEST_ASSERT_EQUAL_STRING("eventos.perdidos", eventos.back()["evento"]);
    TEST_ASSERT_EQUAL(302, eventos.back()["seq"].as<int>());
    TEST_ASSERT_EQUAL(45, eventos.back()["cantidad"].as<int>());
}

void test_eventos_perdidos_nunca_se_descarta() {
    Modulo m;
    arrancarYConfirmar(m);
    ordenYLeerTodo(m, R"({"op":"e1","cmd":"servicio.evento_prueba","cajon":1,"n":300})");
    // Otro desborde completo: el `eventos.perdidos` anterior (seq 302) sigue en la cola.
    ordenYLeerTodo(m, R"({"op":"e2","cmd":"servicio.evento_prueba","cajon":1,"n":300})");

    auto eventos = soloEventos(ordenYLeerTodo(m, R"({"op":"q1","cmd":"eventos.pendientes","cajon":1})"));
    TEST_ASSERT_EQUAL(256, eventos.size());
    TEST_ASSERT_EQUAL(302, eventos.front()["seq"].as<int>());
    TEST_ASSERT_EQUAL_STRING("eventos.perdidos", eventos.front()["evento"]);
    TEST_ASSERT_EQUAL_STRING("eventos.perdidos", eventos.back()["evento"]);
    TEST_ASSERT_EQUAL(603, eventos.back()["seq"].as<int>());
    // Orden de seq estricto, sin repetidos.
    for (size_t i = 1; i < eventos.size(); ++i) {
        TEST_ASSERT_TRUE(eventos[i]["seq"].as<int>() > eventos[i - 1]["seq"].as<int>());
    }
}

void test_ack_con_seq_futuro_no_rompe_nada() {
    Modulo m;
    arrancarYConfirmar(m);
    ordenYLeerTodo(m, R"({"op":"e1","cmd":"servicio.evento_prueba","cajon":1,"n":3})");

    auto salida = ordenYLeerTodo(m, R"({"op":"k1","cmd":"eventos.ack","cajon":1,"hasta_seq":99999})");
    TEST_ASSERT_EQUAL(0, salida[0]["sin_ack"].as<int>());

    // La secuencia sigue donde estaba.
    auto eventos = soloEventos(ordenYLeerTodo(m, R"({"op":"e2","cmd":"servicio.evento_prueba","cajon":1,"n":1})"));
    TEST_ASSERT_EQUAL(1, eventos.size());
    TEST_ASSERT_EQUAL(5, eventos[0]["seq"].as<int>());
    TEST_ASSERT_EQUAL_UINT32(1, m.nucleo.eventosSinAck());
}

void test_parametros_invalidos_de_eventos() {
    Modulo m;
    arrancarYConfirmar(m);

    auto salida = ordenYLeerTodo(m, R"({"op":"k1","cmd":"eventos.ack","cajon":1})");
    TEST_ASSERT_EQUAL_STRING("parametro_invalido", salida[0]["motivo"]);
    TEST_ASSERT_EQUAL_STRING("hasta_seq", salida[0]["clave"]);

    salida = ordenYLeerTodo(m, R"({"op":"k2","cmd":"eventos.ack","cajon":1,"hasta_seq":-3})");
    TEST_ASSERT_EQUAL_STRING("hasta_seq", salida[0]["clave"]);

    salida = ordenYLeerTodo(m, R"({"op":"e1","cmd":"servicio.evento_prueba","cajon":1,"n":0})");
    TEST_ASSERT_EQUAL_STRING("n", salida[0]["clave"]);

    // cajon 0 solo para ping.
    salida = ordenYLeerTodo(m, R"({"op":"q1","cmd":"eventos.pendientes","cajon":0})");
    TEST_ASSERT_EQUAL_STRING("cajon", salida[0]["clave"]);
}

void test_reenvio_intercalado_con_el_ciclo() {
    Modulo m;
    arrancarYConfirmar(m);
    ordenYLeerTodo(m, R"({"op":"e1","cmd":"servicio.evento_prueba","cajon":1,"n":200})");

    // En el primer tick sale la respuesta y solo una parte del reenvío.
    m.transporte.recibir(R"({"op":"q1","cmd":"eventos.pendientes","cajon":1})" "\n");
    m.nucleo.tick();
    auto primero = mensajes(m.transporte.tomarSalida());
    TEST_ASSERT_EQUAL_STRING("q1", primero[0]["op"]);
    TEST_ASSERT_TRUE(primero.size() > 1);
    TEST_ASSERT_TRUE(primero.size() < 50);

    // Un ping en medio del reenvío se atiende enseguida.
    m.transporte.recibir(R"({"op":"p1","cmd":"ping","cajon":1})" "\n");
    m.nucleo.tick();
    auto segundo = mensajes(m.transporte.tomarSalida());
    TEST_ASSERT_EQUAL_STRING("p1", segundo[0]["op"]);

    // El resto termina de salir, en orden.
    std::vector<JsonDocument> todos = soloEventos(primero);
    for (const auto& d : soloEventos(segundo)) todos.push_back(d);
    for (int i = 0; i < 100; ++i) {
        m.nucleo.tick();
        for (const auto& d : soloEventos(mensajes(m.transporte.tomarSalida()))) todos.push_back(d);
    }
    TEST_ASSERT_EQUAL(200, todos.size());
    for (size_t i = 0; i < todos.size(); ++i) {
        TEST_ASSERT_EQUAL(2 + i, todos[i]["seq"].as<int>());
    }
}

void test_reinicio_vacia_la_cola_y_vuelve_a_seq_1() {
    AlmacenVirtual almacen;
    RelojVirtual reloj;
    TransporteMemoria transporte;
    SistemaVirtual sistema;
    argos::hal::Hal hal{reloj, transporte, almacen, sistema};
    {
        Nucleo antes(hal);
        antes.iniciar();
        antes.tick();
    }
    transporte.tomarSalida();
    Nucleo despues(hal);
    despues.iniciar();
    despues.tick();
    auto salida = mensajes(transporte.tomarSalida());
    TEST_ASSERT_EQUAL(1, salida.size());
    TEST_ASSERT_EQUAL(1, salida[0]["seq"].as<int>());
    TEST_ASSERT_EQUAL(2, salida[0]["arranque_id"].as<int>());
    TEST_ASSERT_EQUAL_UINT32(1, despues.eventosSinAck());
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_arranque_queda_en_la_cola_con_seq_1);
    RUN_TEST(test_emitir_10_confirmar_5_y_pedir_pendientes);
    RUN_TEST(test_desborde_con_300_eventos);
    RUN_TEST(test_eventos_perdidos_nunca_se_descarta);
    RUN_TEST(test_ack_con_seq_futuro_no_rompe_nada);
    RUN_TEST(test_parametros_invalidos_de_eventos);
    RUN_TEST(test_reenvio_intercalado_con_el_ciclo);
    RUN_TEST(test_reinicio_vacia_la_cola_y_vuelve_a_seq_1);
    return UNITY_END();
}
