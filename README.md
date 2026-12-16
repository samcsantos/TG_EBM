# Medidor de impedância com AD5933 e STM32

Este repositório contém os arquivos desenvolvidos durante o Trabalho de Conclusão de Curso em Engenharia Biomédica, incluindo o firmware do sistema de medição, os dados obtidos durante os ensaios experimentais e o código utilizado para análise dos resultados.

O sistema utiliza o circuito integrado AD5933 para realizar medições de impedância elétrica, controlado por um microcontrolador STM32F103C8T6 (Blue Pill).

## Estrutura do repositório

```text
TG_EBM/
│
├── medidor_impedancia_controlavel/
│   ├── Core/
│   ├── Drivers/
│   ├── Middlewares/
│   ├── USB_DEVICE/
│   ├── Debug/
│   ├── .project
│   ├── .cproject
│   ├── .ioc
│   └── ...
│
├── resultados_teste/
│   ├── analise_impedancia.py
│   ├── *.csv
│   └── ...
│
├── diagramas/
│   └── ...
│
└── README.md
```

## Hardware utilizado

- STM32F103C8T6 (Blue Pill);
- AD5933;
- ST-Link para programação e depuração;
- Circuito auxiliar de condicionamento e conexão dos componentes.

Os esquemas elétricos e as ligações entre os componentes estão disponíveis na pasta `diagramas/`.

## Firmware

O firmware foi desenvolvido no STM32CubeIDE, utilizando o STM32F103C8T6. O projeto utiliza FreeRTOS para gerenciamento das tarefas, comunicação I2C para controle do AD5933 e USB-CDC para transmissão dos dados de medição.

### 1. Preparação do ambiente

Para compilar e gravar o firmware, é necessário instalar o STM32CubeIDE, disponibilizado gratuitamente pela STMicroelectronics.

Download: https://www.st.com/en/development-tools/stm32cubeide.html

Após a instalação, baixe o repositório para o computador. Isso pode ser feito utilizando a opção `Code > Download ZIP` na página do GitHub ou clonando o repositório com Git.

Caso tenha realizado o download em ZIP, extraia os arquivos antes de continuar.

### 2. Importação do projeto no STM32CubeIDE

Com o STM32CubeIDE aberto:

1. Selecione uma pasta para o workspace, caso ainda não tenha configurado uma.
2. No menu superior, acesse `File > Import...`.
3. Na janela de importação, selecione `General > Existing Projects into Workspace` e clique em `Next`.

   ![Importação de projeto existente](diagramas/importar_projeto.png)

4. Em `Select root directory`, clique em `Browse` e localize a pasta `medidor_impedancia_controlavel`, presente no repositório baixado.
5. O CubeIDE deverá identificar automaticamente o projeto. Selecione-o na lista e clique em `Finish`.

   ![Seleção da pasta do projeto](diagramas/selecionar_projeto.png)

Após a importação, o projeto deverá aparecer no painel `Project Explorer`.

**Importante:** utilize a pasta `medidor_impedancia_controlavel` diretamente. Não crie um projeto novo a partir do arquivo `.ioc`, pois os arquivos de configuração e implementação já estão presentes na pasta.

### 3. Compilação do firmware

Com o projeto importado:

1. Selecione `medidor_impedancia_controlavel` no painel `Project Explorer`.
2. Verifique se a configuração ativa é `Debug`.
3. Acesse `Project > Build Project` ou clique no ícone de martelo na barra superior.

   ![Compilação do firmware](diagramas/compilar_projeto.png)

4. Aguarde a conclusão da compilação.

Se não houver erros, o executável será gerado na pasta `Debug`, com o nome `medidor_impedancia_controlavel.elf`.

### 4. Conexão do ST-Link à Blue Pill

A gravação do firmware é realizada pela interface SWD do microcontrolador.

As conexões necessárias entre o ST-Link e a Blue Pill são:

| ST-Link | STM32F103C8T6 |
|---|---|
| SWDIO | SWDIO |
| SWCLK | SWCLK |
| GND | GND |
| 3.3 V | 3.3 V (se utilizado para alimentação) |

![Ligação do ST-Link à Blue Pill](diagramas/conexao_stlink.png)

**Atenção:** verifique a alimentação da placa antes de realizar as conexões. O STM32F103C8T6 trabalha com alimentação de 3,3 V. Evite alimentar a placa simultaneamente por fontes diferentes sem verificar as conexões elétricas.

### 5. Gravação do firmware

O projeto já contém uma configuração de depuração chamada `medidor_impedancia_controlavel Debug.launch`, configurada para utilizar o ST-Link e a interface SWD.

Com a Blue Pill conectada ao computador por meio do ST-Link:

1. Selecione o projeto no `Project Explorer`.
2. Na barra superior, clique na seta ao lado do botão `Debug`.
3. Selecione a configuração `medidor_impedancia_controlavel Debug`.

   ![Seleção da configuração de depuração](diagramas/configuracao_debug.png)

4. O CubeIDE realizará a compilação, caso necessário, e iniciará a conexão com o ST-Link.
5. Na primeira execução, poderá aparecer uma janela solicitando autorização para alternar para a perspectiva de depuração. Selecione `Switch`.

6. Após a gravação, o programa poderá permanecer pausado no início da execução. Clique em `Resume` (ícone de reprodução verde) ou pressione `F8` para iniciar o firmware.

   ![Execução do firmware](diagramas/executar_firmware.png)

Depois disso, a programação estará concluída. Para executar o firmware novamente sem utilizar o ambiente de depuração, basta reiniciar a placa.

### 6. Comunicação USB

O firmware utiliza a interface USB-CDC do STM32 para disponibilizar uma porta serial virtual no computador.

Após a gravação:

1. Conecte a Blue Pill ao computador pela conexão USB da placa, utilizando um cabo com suporte à transmissão de dados.
2. Verifique se o dispositivo foi reconhecido pelo sistema operacional.
3. Identifique a porta serial virtual disponibilizada.
4. Utilize a interface gráfica compatível com o firmware para estabelecer a comunicação com o equipamento.

A comunicação USB é independente da conexão ST-Link utilizada para gravação e depuração.

## Dados experimentais

A pasta `resultados_teste/` contém os arquivos CSV obtidos durante os ensaios de caracterização do sistema, além do script `analise_impedancia.py`, utilizado para processar os dados.

O script permite calcular valores teóricos de impedância, analisar a repetibilidade das medições, estimar incertezas e comparar os resultados experimentais com os valores esperados.

### Requisitos

- Python 3.8 ou superior.

Não é necessário instalar bibliotecas externas, pois o script utiliza apenas módulos da biblioteca padrão do Python.

### Execução

No terminal, acesse a pasta `resultados_teste/` e execute o script informando o arquivo CSV e os parâmetros do ensaio.

Exemplo:

```bash
python3 analise_impedancia.py med_R1K_10KHZ_CAL1_5K_2000MVPP.csv \
    --tipo R --freq 10k --R 1k --tol-r 1 \
    --rcal 1.5k --tol-rcal 1 --range 2000
```

Para consultar os demais parâmetros disponíveis:

```bash
python3 analise_impedancia.py --help
```

Os arquivos CSV e os parâmetros utilizados nos ensaios podem ser consultados para reproduzir as análises realizadas.

## Diagramas

Os esquemas elétricos, as conexões entre os módulos e as imagens utilizadas para auxiliar na montagem do sistema estão disponíveis na pasta `diagramas/`.
