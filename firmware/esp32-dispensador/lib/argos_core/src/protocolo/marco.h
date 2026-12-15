#pragma once
// Framing del protocolo (decisión 003, Prot. §8.1): NDJSON con sufijo de CRC opcional `*XXXX`.

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>

namespace argos {
namespace protocolo {

constexpr size_t LINEA_MAX = 2048;  // bytes por línea, sufijo incluido (Prot. §1)

// CRC-16/CCITT-FALSE: polinomio 0x1021, inicial 0xFFFF, sin reflexión, XOR final 0.
uint16_t crc16(const uint8_t* datos, size_t largo);

// Arma líneas a partir de bytes sueltos. Una línea que supera LINEA_MAX se descarta entera y
// se resincroniza en el '\n' siguiente. Ignora '\r' (terminales de Windows).
class ReceptorLineas {
public:
    // Agrega un byte. Devuelve true cuando hay una línea completa en linea()/largo().
    bool agregar(uint8_t byte);

    const char* linea() const { return buffer_.data(); }
    size_t largo() const { return largo_listo_; }
    // Líneas tiradas por exceder el máximo.
    uint32_t descartadasPorLargo() const { return descartadas_por_largo_; }

private:
    std::array<char, LINEA_MAX + 1> buffer_{};
    size_t largo_ = 0;
    size_t largo_listo_ = 0;
    bool descartando_ = false;
    uint32_t descartadas_por_largo_ = 0;
};

// Separa el sufijo `*XXXX` (4 dígitos hexadecimales al final) y verifica el CRC.
// Devuelve false si la línea es inválida: CRC distinto, o sin sufijo con `crc_obligatorio`.
// Si es válida, `largo_json` queda con el largo de la parte JSON.
bool verificarMarco(const char* linea, size_t largo, bool crc_obligatorio, size_t& largo_json);

// Agrega `*XXXX\n` a un JSON ya serializado. El emisor lo agrega siempre (Prot. §8.1).
std::string conSufijo(const std::string& json);

}  // namespace protocolo
}  // namespace argos
