# Placar Informativo - Meta 1

## Requisitos implementados

1. Comandos `liga` (mostra identificador) e `desliga` (termina o programa e liberta todos os recursos).

2. Nome do pipe lido da linha de comandos ou do Registry (`HKEY_CURRENT_USER\Software\TrabSO2`, valor `NPIPE`).
Par criado no Registry se não existir. Termina com erro se não estiver disponível em nenhuma fonte.

3. Duas threads: thread principal para comandos do utilizador, `AlertThread` para receção e temporização de alertas.

4. `AlertThread` aguarda no evento `notificar` (reset manual), lê `MSG_ALERTA` (BINARY) do Registry e apresenta a hora e o texto do alerta.

5. Waitable timer gerido com a duração do alerta. Quando expira, apresenta `'---'` com a hora do sistema.