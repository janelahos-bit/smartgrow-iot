# SmartGrow IoT · Arquitetura, Pinagem e Documentação Técnica

**Hardware, firmware, protocolo, aplicativo, contêineres Docker, nuvem e *roadmap***

* **Projeto:** Sistema inteligente de monitoramento microclimático, irrigação automática por histerese com proteção *fail-safe* e predição de estresse hídrico (+2h) via Machine Learning para cultivo protegido de manjericão (*Ocimum basilicum*).
* **Autores do projeto:** Jane de Godoi Lahos e Vinícius Baldo Rocha

---

## 1. Visão geral da arquitetura

O sistema opera em uma arquitetura distribuída de três camadas (**Edge $\rightarrow$ Comunicação Segura $\rightarrow$ Cloud & IA**), na qual o microcontrolador **ESP32-S3** realiza localmente a aquisição de sensores, exibição OLED e controle autônomo da bomba d'água, enquanto publica telemetria JSON criptografada via **MQTT sobre TLS (porta 8883)** para microsserviços conteinerizados em **Docker** na **Oracle Cloud Infrastructure (OCI)**, onde o **Node-RED** orquestra a persistência no banco de séries temporais **InfluxDB 2.7** para visualização em tempo real no **Grafana** e inferência preditiva via **Random Forest**.

### 1.1 Decisões de arquitetura

| Decisão | Motivo |
| :--- | :--- |
| **Controle crítico na borda (*Edge Computing*)** | Manter a lógica de histerese e o bloqueio *fail-safe* dentro do ESP32-S3 garante que o cultivo continue protegido contra seca ou alagamento mesmo se a conexão Wi-Fi ou a nuvem caírem (*trade-off*: menor flexibilidade de ajuste remoto em troca de determinismo e alta disponibilidade física). |
| **Adoção do InfluxDB 2.7 (Banco de Séries Temporais)** | Em vez de um banco relacional tradicional (SQL), escolheu-se o **InfluxDB 2.7** por ser projetado especificamente para cargas de trabalho IoT: otimizado para ingestão contínua e sequencial indexada por *timestamp*, compressão eficiente de séries históricas, políticas nativas de retenção e agregação temporal direta via **Flux**, além de permitir segregar dados reais e sintéticos por meio de *tags* (*trade-off*: menor adequação a consultas relacionais complexas em troca de altíssimo desempenho em telemetria temporal). |
| **Conteinerização dos serviços em Docker na OCI** | Todos os serviços de nuvem (**Eclipse Mosquitto**, **Node-RED**, **InfluxDB 2.7** e **Grafana**) foram implantados em contêineres **Docker** na VM da Oracle Cloud para garantir isolamento de ambiente, facilidade de replicação/migração, reinicialização automática em caso de falha e gestão limpa de volumes persistentes (*trade-off*: pequena sobrecarga de memória do daemon Docker em troca de reprodutibilidade e manutenção simplificada). |
| **Transporte MQTT sobre TLS (porta 8883) com CA própria** | Em vez de MQTT em texto claro (porta 1883), adotou-se TLS com certificado raiz próprio (`SmartGrow Root CA`) e autenticação por usuário/senha para impedir interceptação ou injeção de comandos falsos (*trade-off*: maior tempo de handshake TLS no boot em troca de segurança criptográfica ponta a ponta). |
| **Separação entre atuação determinística e IA consultiva** | A IA (*Random Forest*, horizonte +2h) atua como camada de alerta preventivo no dashboard em vez de acionar o relé diretamente, evitando que oscilações estatísticas provoquem acionamentos físicos indevidos. |

---

## 2. Hardware e pinagem física

### 2.1 Lista de materiais

| # | Item | Especificação usada no protótipo | Observação |
| :--- | :--- | :--- | :--- |
| **1** | Microcontrolador principal | **ESP32-S3 N16R8** (16 MB Flash, 8 MB PSRAM, Wi-Fi 2,4 GHz nativo) | **Armadilha a evitar:** O ESP32-S3 suporta apenas Wi-Fi **2,4 GHz** (não conecta em redes 5 GHz). Na Arduino IDE, habilitar `USB CDC On Boot: Enabled`. |
| **2** | Sensor de umidade do solo | **Módulo HW-103** (saída analógica 0–3,3V, leitura ADC 12 bits: 0–4095) | Evitar submergir os componentes eletrônicos do topo da haste; calibrar faixa seca ($\ge 3500$) e úmida ($\le 2700$). |
| **3** | Sensor de temperatura | **DS18B20** (protocolo digital OneWire, resolução configurada em 10 bits) | Exige resistor de *pull-up* de $4,7\text{ k}\Omega$ entre o pino de dados e 3,3V; leitura assíncrona para não bloquear o loop. |
| **4** | Sensor de umidade do ar | **DHT11** (comunicação digital single-wire) | Respeitar intervalo mínimo de leitura de `2500 ms` (`INTERVALO_DHT`) para evitar leituras `NaN`. |
| **5** | Display local | **OLED 0,96" SSD1306** (resolução 128x64, barramento I2C, endereço `0x3C`) | Alimentado em 3,3V; se o display falhar na inicialização, o firmware trava a bomba desligada por segurança. |
| **6** | Atuador de irrigação | **Módulo Relé HW-383** (5V, ativo em nível lógico `LOW`) + **Mini Bomba Submersa 5V** | Isola eletricamente o circuito de potência da bomba do microcontrolador; nunca operar a bomba fora d'água. |
| **7** | Alimentação e estrutura | Fonte AC/DC **5V 2A** + Aquário de vidro 43L (50x25x35 cm), argila expandida, manta bidim e substrato | Custo total de aquisição realizado: **R$ 87,10** (reaproveitando aquário e itens já disponíveis da dupla). |

### 2.2 Tabela de pinagem

| Módulo | Sinal do módulo | Pino da placa principal (ESP32-S3) | Direção | Observações |
| :--- | :--- | :--- | :--- | :--- |
| **Sensor de Solo (HW-103)** | `AO` (Sinal Analógico) | `GPIO 1` (ADC1_CH0) | Entrada (Analógica) | Evitar pinos ADC2 pois entram em conflito com o rádio Wi-Fi no ESP32. |
| **Sensor Umidade Ar (DHT11)** | `DATA` | `GPIO 4` | Bidirecional (Digital) | Leitura a cada 2,5 segundos com validação de faixa `0%` a `100%`. |
| **Sensor Temp. (DS18B20)** | `DQ` (OneWire) | `GPIO 5` | Bidirecional (Digital) | Configurado em modo não-bloqueante (`setWaitForConversion(false)`). |
| **Display OLED (SSD1306)** | `SDA` (Dados I2C) | `GPIO 8` | Bidirecional (I2C) | Barramento I2C primário inicializado via `Wire.begin(8, 9)`. |
| **Display OLED (SSD1306)** | `SCL` (Clock I2C) | `GPIO 9` | Saída (I2C) | Endereço I2C fixo em `0x3C`. |
| **Módulo Relé (HW-383)** | `IN` (Controle) | `GPIO 18` | Saída (Digital) | **Ativo em `LOW`:** `LOW` = bomba ligada; `HIGH` = bomba desligada (estado seguro no boot). |

### 2.3 Diagrama de ligações
* **Circuito esquemático interativo (Wokwi):** Disponível para inspeção e simulação online em `https://wokwi.com/projects/480584167036903425`.
* **Topologia física:** Barramentos comuns de `3,3V` e `GND` alimentam os sensores (HW-103, DS18B20, DHT11) e o display OLED SSD1306; o módulo relé HW-383 recebe sinal de controle do `GPIO 18` e chaveia a alimentação de `5V` da mini bomba d'água submersa.

### 2.4 Cuidados elétricos
* **Níveis lógicos:** O ESP32-S3 opera estritamente em **3,3V** nos pinos GPIO; aplicar 5V diretamente em entradas analógicas ou digitais danifica o chip.
* **Isolamento e estado seguro no boot:** O pino `GPIO 18` é configurado como saída e imediatamente colocado em nível `HIGH` (relé aberto / bomba desligada) nas primeiras linhas do `setup()`, evitando acionamento acidental durante a inicialização.
* **Prevenção de falsos contatos e umidade:** Os emendamentos de jumpers foram isolados e posicionados fora da área interna úmida do aquário. Caso o fio de sinal do HW-103 se solte ou entre em curto com `GND`, a leitura cai para `<= 100` ADC e a rotina `validarSensorSolo()` bloqueia a bomba automaticamente.

### 2.5 Fotos do protótipo
As evidências visuais da montagem física, hardware e interface encontram-se na pasta `/evidencias` do repositório:
* `evidencias/prototipo_aquario.jpg`: Aquário de 43L com camadas de drenagem (argila expandida + manta bidim) e cultivo ativo de manjericão.
* `evidencias/esp32_s3_hardware.jpg`: Módulo controlador ESP32-S3 N16R8 utilizado no protótipo.
* `evidencias/dashboard_solo_seco.png`, `dashboard_solo_umido.png` e `dashboard_falha_sensor.png`: Telas reais de operação no Grafana comprovando os estados de solo seco, solo hidratado e bloqueio por falha de sensor.

---

## 3. Firmware / Software embarcado

### 3.1 Componentes

| Componente | Responsabilidade |
| :--- | :--- |
| **`manterWiFi()` e `conectarMQTT()`** | Gerenciam a conexão Wi-Fi STA e o cliente `PubSubClient` sobre `WiFiClientSecure` (TLS 8883), realizando reconexões não-bloqueantes a cada 15 segundos sem interromper o controle local. |
| **`lerUmidadeSolo()` e `validarSensorSolo()`** | Realizam 5 amostras analógicas consecutivas no `GPIO 1`, calculam a média e detectam falhas críticas (`<= 100` ADC), exigindo 5 leituras válidas para liberar o sistema pós-falha. |
| **`controlarBomba()` e `desligarBomba()`** | Implementam a máquina de estados de irrigação por histerese (`>= 3500` liga / `<= 2700` desliga) com prioridade absoluta para o bloqueio por falha. |
| **`atualizarTemperatura()` e `atualizarUmidadeAr()`** | Realizam a leitura assíncrona do DS18B20 e do DHT11 com validação de intervalo físico e descarte de valores `NaN`. |
| **`atualizarOLED()` e `atualizarSerial()`** | Atualizam o display SSD1306 a cada 1 segundo e emitem logs estruturados de diagnóstico na porta serial (115200 bps). |
| **`publicarDadosSensores()`** | Serializa os dados validados em formato JSON e publica no tópico `smartgrow/sensores` a cada 5 segundos. |

### 3.2 Partições / Uso de memória

| Partição / Região | Tipo / Tamanho | Uso no SmartGrow |
| :--- | :--- | :--- |
| `nvs` | Data (20 KB) | Armazenamento não-volátil de calibração PHY e parâmetros internos do Wi-Fi. |
| `otadata` | Data (8 KB) | Controle de boot e seleção de slot de atualização OTA. |
| `app0` / `app1` | App (2x 1,25 MB) | Firmware compilado (inclui pilhas Wi-Fi, mbedTLS, `PubSubClient`, GFX/SSD1306 e certificado CA em `PROGMEM`). |
| `spiffs` | Data (1,44 MB) | Sistema de arquivos local reservado para expansão futura de logs offline. |
| **SRAM / Heap** | 512 KB SRAM + 8 MB PSRAM | Buffer JSON alocado estaticamente na pilha (`char payload[220]`) para evitar fragmentação de heap em operação contínua 24/7. |

### 3.3 Opções de configuração

| Constante / Parâmetro | Valor padrão | Função |
| :--- | :--- | :--- |
| `MQTT_BROKER` / `MQTT_PORT` | `"134.65.225.227"` / `8883` | Endereço IP da VM Oracle Cloud e porta segura MQTT/TLS. |
| `MQTT_TOPIC_SENSORES` | `"smartgrow/sensores"` | Tópico de produção assinado pelo Node-RED para gravação no InfluxDB 2.7. |
| `LIMITE_LIGA` / `LIMITE_DESLIGA` | `3500` / `2700` (ADC) | Limiares superior (solo seco) e inferior (solo úmido) da histerese. |
| `LEITURA_MINIMA_VALIDA` | `100` (ADC) | Limiar abaixo do qual o sensor de solo é considerado desconectado ou em falha. |
| `LEITURAS_RECUPERACAO` | `5` | Quantidade de ciclos válidos consecutivos exigidos para destravar a bomba após falha. |
| `INTERVALO_LEITURA` / `ENVIO` | `1000` ms / `5000` ms | Frequência de leitura/atuação local (1s) e publicação na nuvem (5s). |
| `INTERVALO_RECONEXAO` | `15000` ms | Tempo de espera entre tentativas de reconexão Wi-Fi/MQTT (evita interrupção do DHCP). |

### 3.4 Compilar e gravar
* **Toolchain testada:** Arduino IDE 2.x com pacote **Espressif ESP32 Core `3.3.12`** (`esptool v5.3.1`).
* **Bibliotecas necessárias:** `Adafruit GFX Library` (1.13.0), `Adafruit SSD1306` (2.5.17), `Adafruit BusIO` (1.17.4), `DHT sensor library` (1.4.7), `Adafruit Unified Sensor` (1.1.15), `OneWire` (2.3.8), `DallasTemperature` (4.0.6) e `PubSubClient` (2.8).
* **Configuração de placa na IDE (FQBN):** `esp32:esp32:esp32s3:CDCOnBoot=cdc` (Placa: *ESP32S3 Dev Module*, *USB CDC On Boot: Enabled*, *Flash Mode: QIO 80MHz*, *Upload Speed: 921600*).
* **Armadilha conhecida:** Ao copiar trechos de código para um sketch existente, verifique se não há arquivos duplicados na pasta do projeto e sempre preencha `WIFI_SSID`, `WIFI_PASSWORD` e `MQTT_PASSWORD` antes de compilar.

---

## 4. Formato de dados / registro

A comunicação entre o dispositivo e a nuvem utiliza payloads estruturados em **JSON UTF-8** (substituindo formatos binários proprietários para facilitar inspeção no Node-RED e ingestão direta no InfluxDB 2.7):

| Ordem | Tam. | Campo | Tipo | Descrição |
| :--- | :--- | :--- | :--- | :--- |
| **1** | 4–6 B | `temperatura` | `float` / `null` | Temperatura medida pelo DS18B20 em graus Celsius (°C), com 1 casa decimal (`null` se inválida). |
| **2** | 4–6 B | `umidade` | `float` / `null` | Umidade relativa do ar medida pelo DHT11 em percentual (%), com 1 casa decimal (`null` se inválida). |
| **3** | 1–4 B | `umidade_solo_adc` | `integer` | Média de 5 leituras brutas do conversor ADC de 12 bits (`0` a `4095`) no pino `GPIO 1`. |
| **4** | 4–5 B | `bomba_ligada` | `boolean` | Estado lógico atual do atuador de irrigação (`true` = ligada; `false` = desligada). |
| **5** | 4–5 B | `falha_sensor_solo` | `boolean` | Indicador de segurança *fail-safe* (`true` = falha detectada e bomba bloqueada; `false` = normal). |

Exemplo de payload gerado em operação normal:
```json
{"temperatura":29.5,"umidade":58.0,"umidade_solo_adc":2650,"bomba_ligada":false,"falha_sensor_solo":false}
```

---

## 5. Protocolo de comunicação

### 5.1 ESP32-S3 $\rightarrow$ Broker Mosquitto (Docker / Oracle Cloud)

| Mensagem / Tópico | Quando | Significado |
| :--- | :--- | :--- |
| `smartgrow/sensores` (JSON) | Periodicamente a cada `5000 ms` enquanto conectado ao broker. | Telemetria completa em tempo real com leituras ambientais, estado da bomba e flag de segurança. |
| `smartgrow/teste` (Texto) | No momento da conexão MQTT e a cada `10000 ms` (diagnóstico). | Mensagem de *heartbeat* (`"ESP32-S3 conectado via MQTT/TLS"`) para confirmar saúde do túnel TLS. |

### 5.2 Broker Mosquitto $\rightarrow$ ESP32-S3

| Linha / Comando | Efeito |
| :--- | :--- |
| `CONNACK` (TLS Handshake + Auth) | Confirma validação do certificado CA e credenciais do dispositivo, liberando a publicação de telemetria. |
| `PINGRESP` (`KeepAlive = 30s`) | Mantém a sessão TCP/TLS ativa atravessando NAT de roteadores móveis/residenciais. |

### 5.3 Garantias e recuperação
Se o Wi-Fi ou o broker caírem, nenhuma água é desperdiçada e o cultivo não fica desprotegido, pois a histerese e o *fail-safe* executam localmente a cada 1 segundo. O cliente verifica `WiFi.status()` e `clienteMQTT.connected()` em todo ciclo; em caso de queda, tenta reconectar a cada `15000 ms` sem bloquear a leitura dos sensores nem o display OLED. Leituras inválidas dos sensores digitais são enviadas como `null`, evitando picos falsos no banco de séries temporais.

---

## 6. Aplicativo / Software cliente

| Arquivo / Módulo | Função |
| :--- | :--- |
| **Dashboard Grafana (`SmartGrow – Monitoramento Inteligente`)** | Painel operacional em tempo real com 5 cards de status instantâneo (`Temperatura Atual`, `Umidade do Ar`, `Umidade do Solo - Status`, `Estado da Bomba`, `Falha do Sensor de Solo`), 3 gráficos históricos e 1 painel comparativo de IA (`Previsão IA +2h` vs. `Umidade Real`). |
| **`web/index.html` (`SmartGrow` Landing Page)** | Interface web institucional desenvolvida em HTML5/CSS3 apresentando o problema, arquitetura, benefícios e módulos do sistema. |

* **Versões de dependências/plataforma usadas:** Grafana OSS v11.x (executado em contêiner Docker), Node-RED v4.x e navegadores web compatíveis com HTML5/ES6 (Chrome, Edge, Safari).
* **Onde ficam os dados locais e remotos:** A interface web não armazena dados sensíveis ou históricos localmente no dispositivo do usuário (apenas cookies de sessão do Grafana); toda a série temporal e os logs de execução ficam persistidos nos volumes Docker do InfluxDB 2.7 na VM Oracle.

---

## 7. Nuvem / Backend

| Camada | Tecnologia |
| :--- | :--- |
| **Frontend** | Grafana OSS (porta `3000`, consultas em linguagem Flux com `\|> group() \|> last()` para leitura instantânea). |
| **Backend** | Eclipse Mosquitto (MQTT/TLS porta `8883`) + Node-RED (assinatura do tópico `smartgrow/sensores`, parse JSON e escrita no banco). |
| **Banco** | **InfluxDB 2.7** (banco orientado a séries temporais otimizado para IoT, bucket `sensores`, measurement `sensores`, com segregação estrita por *tags* entre dados reais e sintéticos). |
| **Motor de IA** | Python 3 (`scikit-learn` `RandomForestRegressor`, `pandas`, `numpy`) — modelo preditivo com horizonte de +2h ($R^2 = 0,9103$, $MAE = 36,80$ ADC). |
| **Empacotamento** | Contêineres **Docker** (com volumes persistentes e rede interna isolada) hospedados em Máquina Virtual Linux na **Oracle Cloud Infrastructure (OCI)**. |

### 7.1 Contrato de envio / API
* **Endpoint:** Protocolo MQTT v3.1.1 sobre TLS 1.2+ no host `134.65.225.227`, porta `8883`, tópico `smartgrow/sensores`.
* **Autenticação:** Usuário (`smartgrow`) e senha obrigatórios no pacote `CONNECT` + validação de cadeia X.509 (`SmartGrow Root CA`).
* **Formato do corpo e limites de tamanho:** Payload JSON UTF-8 com limite máximo padrão de `256 bytes` no `PubSubClient` (payload médio real de `~115 bytes`, envio unitário a cada 5s).
* **Regras de validação por campo:** O nó `Preparar dados para InfluxDB` valida tipos numéricos (`temperatura`: -55 a 125 °C; `umidade`: 0 a 100%; `umidade_solo_adc`: 0 a 4095) e booleanos (`bomba_ligada`, `falha_sensor_solo`), descartando campos `null` antes da escrita e atribuindo a tag `origem="esp32_real"`.

### 7.2 Segurança
Política *fail-closed* por padrão: o broker Mosquitto recusa conexões anônimas e conexões não criptografadas na porta `8883`; no hardware, qualquer leitura inválida de solo trava o relé em estado aberto (`HIGH` / bomba desligada). Senhas de Wi-Fi, senhas do broker MQTT, tokens de escrita do InfluxDB e chaves privadas (`ca.key` e `server.key`) **nunca** são incluídos no código-fonte público ou imagens de contêiner. O transporte dispositivo-nuvem exige TLS 1.2+, recomendando-se proxy reverso HTTPS para acesso externo ao Grafana.

---

## 8. Estrutura do repositório

```text
smartgrow-iot/
├── README.md                                      # Relatório Técnico principal do projeto
├── .gitignore                                     # Bloqueia arquivos locais com senhas, chaves (.key/.pem) e caches
├── firmware/
│   └── SmartGrow_com_WiFi_MQTT_TLS.ino            # Código C++ embarcado do ESP32-S3 (Etapa 4 + Tempo Real)
├── node-red/
│   └── flows_smartgrow.json                       # Fluxo de ingestão MQTT -> Node-RED -> InfluxDB 2.7
├── ia/
│   └── SmartGrow_Predicao_Umidade.ipynb           # Notebook Colab com treinamento e validação Random Forest (+2h)
├── web/
│   └── index.html                                 # Interface web institucional SmartGrow
├── docs/
│   ├── Arquitetura_Pinagem_Documentacao_Tecnica.md # Este documento técnico completo
│   ├── Manual_de_uso.md                           # Guia prático de instalação, operação e solução de problemas
│   └── Dossie_Planejamento_Time10.pdf             # TAP, Requisitos, BOM e Cronograma (IFSP Catanduva)
└── evidencias/
    ├── prototipo_aquario.jpg                      # Cultivo real de manjericão no aquário de 43L
    ├── esp32_s3_hardware.jpg                      # Placa ESP32-S3 N16R8 utilizada
    ├── dashboard_solo_seco.png                    # Teste validado: Solo Seco + Bomba Ligada
    ├── dashboard_solo_umido.png                   # Teste validado: Solo Molhado + Bomba Desligada
    └── dashboard_falha_sensor.png                 # Teste validado: Falha de Sensor + Bloqueio Fail-Safe
```

---

## 9. Matriz de verificação, ambientes e controle de revisão

### 9.1 Matriz de validação técnica (Hardware, Nuvem e IA)

| ID | Cenário testado | Condição de entrada | Resultado observado | Status |
| :--- | :--- | :--- | :--- | :--- |
| **CT-01** | Irrigação por histerese (Solo Seco) | `umidade_solo_adc >= 3500` e `falha = false` | Relé ativado (`LOW`), bomba ligada e card Grafana alterado para `Seco` / `LIGADA`. | **Aprovado** |
| **CT-02** | Desligamento por histerese (Solo Úmido) | `umidade_solo_adc <= 2700` após irrigação | Relé desativado (`HIGH`), bomba desligada e card alterado para `Molhado` / `DESLIGADA`. | **Aprovado** |
| **CT-03** | Zona morta da histerese | `2701 <= umidade_solo_adc <= 3499` | Mantém o estado anterior da bomba sem chaveamentos intermitentes. | **Aprovado** |
| **CT-04** | Proteção *fail-safe* de sensor | `umidade_solo_adc <= 100` (fio solto/curto) | Trava imediata (`falha_sensor_solo = true`), bomba desligada e alerta vermelho. | **Aprovado** |
| **CT-05** | Recuperação gradual pós-falha | Retorno de leitura `> 100` ADC | Exige 5 leituras válidas consecutivas antes de destravar a operação da bomba. | **Aprovado** |
| **CT-06** | Transporte seguro MQTT/TLS | Conexão na porta `8883` com `SmartGrow Root CA` | Handshake TLS concluído e ingestão contínua no bucket `sensores` do InfluxDB 2.7. | **Aprovado** |
| **CT-07** | Predição de estresse hídrico (+2h) | Janela temporal de validação (*Random Forest*) | $R^2 = 0,9103$ e $MAE = 36,80$ ADC, superando a meta de $R^2 > 0,85$. | **Aprovado** |

### 9.2 Orquestração Docker na Oracle Cloud (OCI)
Os quatro serviços centrais executam em contêineres Docker isolados na instância Linux da OCI (IP `134.65.225.227`) com políticas de reinicialização automática (`restart: unless-stopped`) e volumes persistentes:

| Contêiner | Imagem base | Portas expostas / internas | Persistência e função |
| :--- | :--- | :--- | :--- |
| **`smartgrow-mosquitto`** | `eclipse-mosquitto:2` | `8883/tcp` (TLS externa) | Volumes `/mosquitto/config`, `/certs` e `/data`; broker autenticado. |
| **`smartgrow-nodered`** | `nodered/node-red:latest` | `1880/tcp` (admin restrito) | Volume `/data`; assina `smartgrow/sensores` e grava no InfluxDB. |
| **`smartgrow-influxdb`** | `influxdb:2.7` | `8086/tcp` (rede interna) | Volume `/var/lib/influxdb2`; séries temporais (bucket `sensores`). |
| **`smartgrow-grafana`** | `grafana/grafana-oss` | `3000/tcp` (dashboard web) | Volume `/var/lib/grafana`; painéis em tempo real e série IA (+2h). |

---

## 10. *Roadmap* de evolução e melhorias futuras de baixo custo

Com o objetivo de ampliar a autonomia operacional e a experiência do usuário final sem adicionar novos componentes físicos que encareçam o produto (mantendo o custo de hardware na faixa de ~R$ 87,10), planeja-se a evolução incremental puramente por software nas camadas de aplicativo, firmware e nuvem:

| Melhoria proposta | Camada afetada | Custo adicional | Descrição técnica e benefício operacional |
| :--- | :--- | :--- | :--- |
| **1. Aplicativo Mobile / PWA com Acionamento Remoto** | Aplicativo Cliente + MQTT (`smartgrow/comandos`) | **R$ 0,00** (Software / PWA) | Aplicativo móvel leve (*Progressive Web App* ou Android nativo) conectado via MQTT/WebSockets permitindo visualizar o estado da horta no celular e acionar a irrigação manualmente com um toque. Inclui temporizador máximo de segurança (ex.: `15s` por pulso) e respeita com prioridade absoluta o bloqueio *fail-safe* local. |
| **2. Perfis de Cultivo e Calibração Remota (OTA Config)** | Aplicativo + Firmware (NVS / `Preferences`) | **R$ 0,00** (Firmware) | Seleção pré-configurada de culturas no aplicativo (ex.: manjericão, alface, hortelã, tomate-cereja) que envia via MQTT os limiares ideais de histerese (`LIMITE_LIGA` / `LIMITE_DESLIGA`) e os salva na memória não-volátil (NVS) do ESP32-S3, dispensando regravação via cabo USB. |
| **3. Alertas Push via Telegram / WhatsApp** | Nuvem (Node-RED em Docker) | **R$ 0,00** (Nós gratuitos Node-RED) | Integração nativa no fluxo do Node-RED para disparar notificações instantâneas no celular do produtor em dois eventos críticos: detecção de falha física no sensor de solo ou alerta preventivo da IA indicando solo seco nas próximas 2 horas. |
| **4. Sensor Virtual de Nível do Reservatório** | Firmware / Node-RED (Software) | **R$ 0,00** (Elimina sensor físico extra) | Cálculo acumulado do tempo em que `bomba_ligada` permanece ativa multiplicado pela vazão nominal da bomba (L/min), estimando o volume de água restante no reservatório e emitindo aviso preventivo de reabastecimento sem precisar instalar boia ou sensor ultrassônico. |
| **5. Agendamento Contínuo da IA e Modo Economia de Energia** | Nuvem (`Cron` Linux) + Firmware (`Wi-Fi Sleep`) | **R$ 0,00** (Otimização) | Execução agendada via `cron` na VM Oracle a cada 30 minutos para atualizar continuamente a curva `Previsão IA (+2h)` no InfluxDB 2.7, combinada ao gerenciamento de economia de energia do modem Wi-Fi no ESP32-S3 para suportar operação em baterias/painel solar compacto. |

### 10.1 Arquitetura do comando remoto seguro (Irrigação Manual via Celular)
Para garantir que o acionamento manual pelo celular não comprometa a segurança física do cultivo nem cause transbordamento caso a conexão com a internet caia durante uma rega remota, o protocolo de comando seguirá três regras obrigatórias:
1. **Tópico dedicado e autenticado:** O aplicativo publica no tópico autenticado `smartgrow/comandos` o payload `{"acao":"IRRIGAR_PULSO","duracao_seg":15}`.
2. **Prioridade absoluta da trava *fail-safe*:** Se `falhaSensorSolo` estiver ativa (leitura `<= 100` ADC), o ESP32-S3 ignora o comando remoto e responde com status de bloqueio.
3. **Desligamento autônomo por tempo limite:** A bomba desliga automaticamente ao fim da duração solicitada (máximo 30 segundos por pulso) ou assim que o sensor atingir `LIMITE_DESLIGA` (`<= 2700` ADC), mesmo que o celular perca sinal.

### 10.2 Referências oficiais e histórico de revisões
* **Repositório oficial no GitHub:** `https://github.com/janelahos-bit`
* **Circuito e simulação oficial no Wokwi:** `https://wokwi.com/projects/480584167036903425`

| Versão | Data | Autoria | Descrição da alteração |
| :--- | :--- | :--- | :--- |
| **1.0** | Set/2026 | Jane de Godoi Lahos e Vinícius Baldo Rocha | Consolidação inicial da arquitetura, pinagem e firmware da Etapa 4. |
| **2.0** | Out/2026 | Jane de Godoi Lahos e Vinícius Baldo Rocha | Inclusão da justificativa do InfluxDB 2.7, Docker na OCI e tabela de partições. |
| **3.0** | Nov/2026 | Jane de Godoi Lahos e Vinícius Baldo Rocha | Adição da Seção 9 (Matriz de verificação técnica, mapeamento Docker e controle de revisão). |
| **4.0** | Nov/2026 | Jane de Godoi Lahos e Vinícius Baldo Rocha | Inclusão da Seção 10 (*Roadmap* de melhorias futuras de baixo custo: App Mobile/PWA com irrigação manual, perfis de cultivo OTA, alertas Telegram/WhatsApp e sensor virtual de nível). |