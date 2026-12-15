// Pruebas del HAL virtual y del núcleo (pio test -e native).
#include <hal_virtual.h>
#include <nucleo.h>
#include <unity.h>

#include <cstdio>
#include <string>

using argos::hal_virtual::AlmacenVirtual;
using argos::hal_virtual::RelojVirtual;
using argos::hal_virtual::SistemaVirtual;
using argos::hal_virtual::TransporteMemoria;

namespace {
const char* ARCHIVO_ESTADO = "test_almacen_virtual.json";
}

void setUp() {
    std::remove(ARCHIVO_ESTADO);
}

void tearDown() {
    std::remove(ARCHIVO_ESTADO);
}

void test_reloj_arranca_en_cero_y_avanza() {
    RelojVirtual reloj;
    TEST_ASSERT_EQUAL_UINT32(0, reloj.ms());
    reloj.avanzar(250);
    reloj.avanzar(750);
    TEST_ASSERT_EQUAL_UINT32(1000, reloj.ms());
}

void test_reloj_desborda_como_millis() {
    RelojVirtual reloj;
    reloj.fijar(0xFFFFFFF0u);
    reloj.avanzar(0x20);
    TEST_ASSERT_EQUAL_UINT32(0x10, reloj.ms());
}

void test_almacen_guarda_y_lee_enteros_y_textos() {
    AlmacenVirtual almacen;
    int32_t entero = 0;
    std::string texto;

    TEST_ASSERT_FALSE(almacen.leerEntero("arranque_id", entero));
    TEST_ASSERT_TRUE(almacen.escribirEntero("arranque_id", 57));
    TEST_ASSERT_TRUE(almacen.leerEntero("arranque_id", entero));
    TEST_ASSERT_EQUAL_INT32(57, entero);

    TEST_ASSERT_TRUE(almacen.escribirTexto("motivo_fuera", "atasco"));
    TEST_ASSERT_TRUE(almacen.leerTexto("motivo_fuera", texto));
    TEST_ASSERT_EQUAL_STRING("atasco", texto.c_str());
}

void test_almacen_cambiar_tipo_reemplaza_la_clave() {
    AlmacenVirtual almacen;
    int32_t entero = 0;
    std::string texto;

    almacen.escribirEntero("clave", 1);
    almacen.escribirTexto("clave", "uno");
    TEST_ASSERT_FALSE(almacen.leerEntero("clave", entero));
    TEST_ASSERT_TRUE(almacen.leerTexto("clave", texto));
}

void test_almacen_borrar() {
    AlmacenVirtual almacen;
    int32_t entero = 0;

    almacen.escribirEntero("clave", 1);
    TEST_ASSERT_TRUE(almacen.borrar("clave"));
    TEST_ASSERT_FALSE(almacen.leerEntero("clave", entero));
    TEST_ASSERT_FALSE(almacen.borrar("clave"));
}

void test_almacen_sobrevive_al_reinicio_con_archivo() {
    {
        AlmacenVirtual almacen(ARCHIVO_ESTADO);
        almacen.escribirEntero("arranque_id", 58);
        almacen.escribirTexto("motivo_fuera", "sensor");
    }
    AlmacenVirtual recargado(ARCHIVO_ESTADO);
    int32_t entero = 0;
    std::string texto;
    TEST_ASSERT_TRUE(recargado.leerEntero("arranque_id", entero));
    TEST_ASSERT_EQUAL_INT32(58, entero);
    TEST_ASSERT_TRUE(recargado.leerTexto("motivo_fuera", texto));
    TEST_ASSERT_EQUAL_STRING("sensor", texto.c_str());
}

void test_nucleo_tick_no_bloquea_y_vacia_la_entrada() {
    RelojVirtual reloj;
    TransporteMemoria transporte;
    AlmacenVirtual almacen;
    SistemaVirtual sistema;
    argos::hal::Hal hal{reloj, transporte, almacen, sistema};
    argos::Nucleo nucleo(hal);

    transporte.recibir(std::string(200, 'x'));
    nucleo.tick();
    nucleo.tick();

    TEST_ASSERT_EQUAL_UINT32(2, nucleo.vueltas());
    TEST_ASSERT_EQUAL(0, transporte.disponibles());
    TEST_ASSERT_TRUE(transporte.tomarSalida().empty());  // 200 bytes sin '\n': no forman línea
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(test_reloj_arranca_en_cero_y_avanza);
    RUN_TEST(test_reloj_desborda_como_millis);
    RUN_TEST(test_almacen_guarda_y_lee_enteros_y_textos);
    RUN_TEST(test_almacen_cambiar_tipo_reemplaza_la_clave);
    RUN_TEST(test_almacen_borrar);
    RUN_TEST(test_almacen_sobrevive_al_reinicio_con_archivo);
    RUN_TEST(test_nucleo_tick_no_bloquea_y_vacia_la_entrada);
    return UNITY_END();
}
