# 0001 — C++20, JUCE e CMake

Status: decisão inicial, revisável conforme os requisitos de produto.

## Contexto

Precisamos tocar um instrumento com uma interface de áudio no macOS, sem DAW,
e desenvolver os algoritmos de DSP. O repositório começa sem código existente.

## Decisão

- C++20 para processamento e aplicação.
- Núcleo DSP sem dependências de backend, testável offline.
- JUCE para janela, controles e seleção/gestão de dispositivos.
- CMake 3.22+ com alvo standalone opcional e JUCE obtido explicitamente.
- JUCE `8.0.17-security` como referência fixa inicial; sem seguir `master`.
- Nenhum formato de plugin ou host de plugins no primeiro marco.

## Consequências

A separação permite evoluir e testar DSP sem placa conectada. O app usa o
ciclo de vida de dispositivos do JUCE. É preciso instalar as ferramentas de
compilação, validar a versão no macOS alvo e decidir os termos de distribuição.
O suporte mínimo de macOS e builds universais serão definidos após testar o
hardware disponível; a base usa o alvo padrão da toolchain instalada.

## Alternativas

Swift com Core Audio exigiria manter uma fronteira adicional com o núcleo DSP.
Core Audio direto em C++/Objective-C++ permitiria controle mais específico,
com mais infraestrutura de dispositivos e interface a implementar.
Essas alternativas podem ser revisitadas se o JUCE deixar de atender o produto.

## Fontes

- [CMake no JUCE da versão selecionada](https://github.com/juce-framework/JUCE/blob/8.0.17-security/docs/CMake%20API.md)
- [Release selecionada](https://github.com/juce-framework/JUCE/releases/tag/8.0.17-security)
