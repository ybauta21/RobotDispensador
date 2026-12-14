#include "marco.h"

namespace argos {
namespace protocolo {

namespace {

constexpr size_t LARGO_SUFIJO = 5;  // '*' + 4 dígitos

int valorHex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

}  // namespace

uint16_t crc16(const uint8_t* datos, size_t largo) {
    uint16_t crc = 0xFFFF;
    for (size_t i = 0; i < largo; ++i) {
        crc ^= static_cast<uint16_t>(datos[i]) << 8;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000) ? static_cast<uint16_t>((crc << 1) ^ 0x1021)
                                 : static_cast<uint16_t>(crc << 1);
        }
    }
    return crc;
}

bool ReceptorLineas::agregar(uint8_t byte) {
    if (byte == '\n') {
        const bool habia_descarte = descartando_;
        descartando_ = false;
        const size_t largo = largo_;
        largo_ = 0;
        if (habia_descarte) {
            return false;  // Fin de la línea demasiado larga: se resincroniza acá.
        }
        buffer_[largo] = '\0';
        largo_listo_ = largo;
        return true;
    }
    if (byte == '\r' || descartando_) {
        return false;
    }
    if (largo_ >= LINEA_MAX) {
        descartando_ = true;
        largo_ = 0;
        ++descartadas_por_largo_;
        return false;
    }
    buffer_[largo_++] = static_cast<char>(byte);
    return false;
}

bool verificarMarco(const char* linea, size_t largo, bool crc_obligatorio, size_t& largo_json) {
    const bool tiene_sufijo = largo >= LARGO_SUFIJO && linea[largo - LARGO_SUFIJO] == '*' &&
                              valorHex(linea[largo - 4]) >= 0 && valorHex(linea[largo - 3]) >= 0 &&
                              valorHex(linea[largo - 2]) >= 0 && valorHex(linea[largo - 1]) >= 0;
    if (!tiene_sufijo) {
        largo_json = largo;
        return !crc_obligatorio;
    }
    uint16_t recibido = 0;
    for (size_t i = largo - 4; i < largo; ++i) {
        recibido = static_cast<uint16_t>((recibido << 4) | valorHex(linea[i]));
    }
    largo_json = largo - LARGO_SUFIJO;
    return crc16(reinterpret_cast<const uint8_t*>(linea), largo_json) == recibido;
}

std::string conSufijo(const std::string& json) {
    static const char HEX[] = "0123456789ABCDEF";
    const uint16_t crc = crc16(reinterpret_cast<const uint8_t*>(json.data()), json.size());
    std::string linea;
    linea.reserve(json.size() + LARGO_SUFIJO + 1);
    linea += json;
    linea += '*';
    linea += HEX[(crc >> 12) & 0xF];
    linea += HEX[(crc >> 8) & 0xF];
    linea += HEX[(crc >> 4) & 0xF];
    linea += HEX[crc & 0xF];
    linea += '\n';
    return linea;
}

}  // namespace protocolo
}  // namespace argos
