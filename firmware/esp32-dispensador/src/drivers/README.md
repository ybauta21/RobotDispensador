# drivers/
Un módulo por hardware: `motor` (L298N), `solenoide` (MOSFET), `rele`, `balanza` (HX711), `entradas` (MCP23017: finales de carrera e IR).
No conocen el protocolo: solo exponen funciones como `motor.moverHasta(pos)`.
