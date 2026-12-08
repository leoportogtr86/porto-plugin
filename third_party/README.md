# Dependências locais

O DSP não depende do JUCE. Para compilar a aplicação macOS, obtenha o checkout
de referência, a partir da raiz do projeto:

```sh
git clone --depth 1 --branch 8.0.17-security https://github.com/juce-framework/JUCE.git third_party/JUCE
```

O conteúdo baixado é ignorado pelo Git. Para usar outra localização, passe
`-DPORTO_JUCE_PATH=/caminho/para/JUCE` à configuração CMake.

A versão é fixa para evitar alterações silenciosas de APIs. Atualizações devem
ser explícitas, com compilação e testes do aplicativo. Consulte os arquivos de
licença desse checkout antes de distribuir; nenhuma licença do projeto é
assumida automaticamente.

## NAM Core

O aplicativo usa o núcleo oficial do Neural Amp Modeler para inferência NAM/A2
e convolução de IR, na revisão fixa `d3189ed482ded880c128bf312941266c4fa5ceec`.
O preset `dsp-debug` continua sem dependências externas.

```sh
git clone https://github.com/sdatkinson/NeuralAmpModelerCore.git third_party/NeuralAmpModelerCore
git -C third_party/NeuralAmpModelerCore checkout d3189ed482ded880c128bf312941266c4fa5ceec
git -C third_party/NeuralAmpModelerCore submodule update --init --recursive
```

Outra localização pode ser informada com `-DPORTO_NAM_PATH=/caminho/para/NeuralAmpModelerCore`.
O CMake do Porto compila somente o núcleo, com `-O3` e sem `fast-math`,
inclusive no Debug. Não usa as opções `-Ofast` das ferramentas upstream.
`NAM_SAMPLE_FLOAT` e `NAM_ENABLE_A2_FAST` são consistentes no motor e no host.
Os objetos são vinculados integralmente para manter os registros das arquiteturas.

NAM Core usa licença MIT; Eigen e demais dependências conservam suas próprias
licenças. Consulte os arquivos dos checkouts e as licenças dos modelos/IRs antes
de distribuir. Nenhum modelo ou IR de terceiros é incluído no aplicativo.
