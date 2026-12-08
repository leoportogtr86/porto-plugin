# Porto Pedalboard — instruções para o Codex

## Objetivo
Desenvolver uma pedaleira standalone para macOS: instrumento → interface de
áudio → DSP em tempo real → saída da interface. O primeiro instrumento é
guitarra/baixo com entrada mono e saída dual mono. O projeto não exige uma DAW.

## Antes de trabalhar
- Leia `README.md`, `docs/architecture.md` e `docs/roadmap.md`.
- Identifique o marco atual e implemente uma alteração pequena e verificável.
- Mantenha documentação em português e identificadores de código em inglês.
- Não adicione frameworks, formatos de plugin ou novos serviços sem necessidade.

## Organização
- `src/dsp/`: C++20 puro; sem dependência de JUCE, GUI ou hardware.
- `apps/standalone/`: aplicação JUCE, dispositivos, interface e adaptação de áudio.
- `tests/`: testes determinísticos do DSP, sem placa de áudio.
- `docs/`: arquitetura, decisões, roteiro e protocolo de validação real.
- `third_party/`: dependências locais opcionais, ignoradas pelo Git.

## Contrato de tempo real
- Dentro do callback/processamento: nenhum mutex, alocação/desalocação,
  acesso a disco/rede, log, espera, exceção ou chamada de interface gráfica.
- Aloque buffers e calcule coeficientes em `prepare()`, fora do processamento.
- UI publica parâmetros escalares por atômicos lock-free; o áudio lê uma vez
  por bloco e suaviza alterações por amostra. Estado do DSP pertence ao áudio.
- Alterações de dispositivos e `prepare()` ocorrem com o callback parado,
  usando o ciclo de vida do backend.
- Todo canal de saída precisa ser preenchido; entrada inexistente gera silêncio.
- Documente unidades, faixa de parâmetros, latência e comportamento de bypass.
- Não habilite `fast-math`: a proteção contra NaN/Inf depende de `isfinite`.

## Validação e conclusão
1. DSP: `cmake --preset dsp-debug`, `cmake --build --preset dsp-debug`,
   `ctest --preset dsp-debug`.
2. Aplicação: use o preset `macos-debug` e compile `PortoPedalboard`.
3. Mudou o DSP? Teste silêncio, valores extremos, taxas de amostragem e
   continuidade entre blocos; confira se o teste verifica comportamento audível.
4. Mudou áudio/dispositivos? Siga `docs/audio-validation.md` com hardware real.
5. Informe os arquivos alterados, verificações executadas e limitações.
   Nunca afirme ter ouvido áudio ou medido latência sem realizar a medição.

## Limites iniciais
O overdrive atual é um protótipo de waveshaping sem oversampling. Amplificador,
cabinet/IR, MIDI, presets persistentes e plugins AU/VST3 são etapas futuras.
Consulte a licença da versão do JUCE antes de distribuir a aplicação.
