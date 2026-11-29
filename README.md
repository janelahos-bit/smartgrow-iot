# 🌱 SmartGrow IoT · Relatório Técnico

**Sistema inteligente de monitoramento ambiental, irrigação automatizada por histerese com proteção *fail-safe* e predição de estresse hídrico via Machine Learning.**

* **Projeto:** Plataforma IoT de baixo custo (BOM de R$ 87,10 no protótipo) que resolve o desperdício hídrico e a perda de produtividade causados pela irrigação manual sem acompanhamento contínuo em cultivos de pequeno porte e ambientes controlados.
* **Autores do projeto:** Jane de Godoi Lahos e Vinícius Baldo Rocha

---

## 1. Resumo

O **SmartGrow IoT** é uma solução ponta a ponta de agricultura inteligente validada no cultivo protegido de manjericão (*Ocimum basilicum*) em um ambiente controlado de 43 litros (aquário adaptado). Na camada física (*Edge*), um microcontrolador **ESP32-S3 N16R8** realiza a leitura não-bloqueante da umidade do substrato (sensor HW-103), temperatura ambiente (DS18B20) e umidade relativa do ar (DHT11), exibindo os diagnósticos em um display OLED SSD1306 local e executando o controle determinístico de uma mini bomba submersa (via relé isolado) por meio de lógica de histerese e trava de segurança (*fail-safe*). Quando conectado via Wi-Fi (2,4 GHz), o dispositivo transmite pacotes JSON criptografados via **MQTT sobre TLS (porta 8883)** para uma máquina virtual na **Oracle Cloud Infrastructure (OCI)**, onde os microsserviços conteinerizados em **Docker** — **Eclipse Mosquitto**, **Node-RED**, **InfluxDB 2.7** e **Grafana** — ingerem, armazenam em série temporal, visualizam em tempo real e alimentam um modelo **Random Forest Regressor** que antecipa o estresse hídrico com **2 horas de antecedência**.

Este relatório cobre o contexto e a evolução do escopo, os requisitos funcionais e não funcionais, a arquitetura em camadas com conteinerização Docker e banco orientado a séries temporais InfluxDB 2.7, as decisões de implementação embarcada e em nuvem, a metodologia de verificação (simulação Wokwi, bancada, injeção de cenários e validação temporal da IA), os resultados quantitativos alcançados, os problemas diagnosticados e corrigidos (causa raiz e correção), os pontos em aberto com seus respectivos testes decisivos, as limitações conhecidas, os aspectos éticos e legais e o *roadmap* de evolução de baixo custo.

---

## 2. Introdução e objetivos

### 2.1 Contexto
O projeto partiu da necessidade de pequenos produtores rurais e cultivadores urbanos reduzirem perdas agrícolas e desperdícios de água decorrentes do manejo reativo ("no olhômetro") ou de rotinas manuais sem telemetria contínua. Conforme registrado no Dossiê de Planejamento do Time 10 (IFSP Câmpus Catanduva), o escopo inicial previa apenas monitoramento básico, irrigação automática local e visualização simples em dashboard, deixando a Inteligência Artificial e a segurança criptográfica como trabalhos futuros. Ao longo das etapas de engenharia (Etapas 1 a 4), a arquitetura evoluiu para incorporar processamento local autônomo na borda, comunicação cifrada via MQTT/TLS com Autoridade Certificadora própria (`SmartGrow Root CA`), orquestração em contêineres Docker na Oracle Cloud e antecipação do módulo preditivo de Machine Learning integrado ao Grafana.

### 2.2 Objetivo geral
Desenvolver e validar um sistema IoT acessível (orçamento de materiais de R$ 87,10 no protótipo) e autônomo para pequenos produtores e cultivadores, capaz de monitorar variáveis microclimáticas, automatizar a irrigação com segurança contra falhas de leitura e prever tendências de déficit hídrico sem comprometer a integridade ou a privacidade dos dados.

### 2.3 Objetivos específicos
* **Objetivo específico 1 — Monitoramento e telemetria contínua:** Coletar umidade do solo (ADC 12-bit), temperatura (°C) e umidade do ar (%) em ciclos não-bloqueantes de 1 segundo e transmitir pacotes JSON via MQTT/TLS a cada 5 segundos.
* **Objetivo específico 2 — Atuação segura por histerese e *fail-safe*:** Controlar o acionamento da bomba d'água por faixa de histerese para evitar desgaste eletromecânico e implementar bloqueio automático imediato caso o sensor de solo apresente leitura anômala ou desconexão.
* **Objetivo específico 3 — Predição preventiva de estresse hídrico:** Treinar e integrar um modelo de regressão (*Random Forest*) sobre séries temporais históricas no InfluxDB 2.7 capaz de prever a umidade do substrato com 2 horas de antecedência atingindo coeficiente de determinação $R^2 > 0,85$.
* **Objetivo específico 4 — Segurança e proteção de dados:** Garantir confidencialidade e autenticidade no tráfego de rede por meio de TLS (porta 8883), isolar serviços em Docker e sanitizar integralmente o código-fonte e a documentação pública para impedir o vazamento de senhas, tokens ou chaves privadas.

---

## 3. Escopo e requisitos

### 3.1 Dentro do escopo
* **Capacidades centrais:** Aquisição contínua de sensores, filtragem por média móvel, exibição local em display OLED, acionamento automático de bomba por histerese, proteção *fail-safe* contra falha de sensor, persistência histórica em banco de séries temporais, dashboard web responsivo em tempo real e predição de umidade (+2h) por IA.
* **Hardware usado:** Microcontrolador ESP32-S3 N16R8, sensor de umidade do solo HW-103, sensor digital de temperatura DS18B20, sensor de umidade do ar DHT11, display OLED SSD1306 I2C (128x64), módulo relé HW-383 (ativo em `LOW`), mini bomba submersa 5V, reservatório/aquário de vidro de 43L (50x25x35 cm), argila expandida, manta bidim e substrato.
* **Software/firmware/stack usados:** Firmware em C++ (Arduino Core ESP32 v3.3.12), simulador Wokwi, broker Eclipse Mosquitto (TLS 8883), Node-RED, InfluxDB 2.7, Grafana (conteinerizados em Docker) e Python (`scikit-learn`, `pandas`, `numpy`) hospedados em VM na Oracle Cloud Infrastructure (OCI).

### 3.2 Fora do escopo
* **O que foi deliberadamente deixado de fora e por quê:** Projetos de fazendas verticais fechadas (como *Farmbox* ou *Plenty*) e dosagem química automatizada de nutrientes/pH/condutividade elétrica (EC) foram deixados fora do escopo para preservar o baixo custo e a simplicidade operacional.
* **Plataformas/dispositivos não suportados na versão atual:** Redes Wi-Fi de 5 GHz (incompatíveis com o rádio 2,4 GHz do ESP32-S3) e aplicativos móveis nativos dedicados para Android/iOS nesta entrega inicial (substituídos pela interface web responsiva do Grafana, estando o App Mobile/PWA com acionamento manual remoto mapeado na Seção 10 da Documentação Técnica).
* **Funcionalidades adjacentes não implementadas:** Iluminação artificial forçada (optou-se por aproveitar iluminação natural e ventilação moderada regional após consulta técnica agrícola) e acionamento físico direto do relé pela IA (mantida como camada consultiva preventiva por segurança).

### 3.3 Requisitos principais

| ID | Requisito | Onde é tratado |
| :--- | :--- | :--- |
| **R1** | Monitorar continuamente umidade do solo (ADC), temperatura (°C) e umidade do ar (%) e exibir localmente e remotamente. | Firmware (`lerUmidadeSolo`, `atualizarTemperatura`, `atualizarUmidadeAr`, `atualizarOLED`) e Grafana. |
| **R2** | Acionar a bomba automaticamente por histerese e bloquear imediatamente o relé em caso de leitura inválida do sensor de solo (*fail-safe*). | Firmware (`validarSensorSolo`, `controlarBomba`, `desligarBomba`) e circuito relé HW-383. |
| **R3** | Persistir o histórico contínuo das medições em banco de séries temporais otimizado para IoT, separando estritamente dados reais e sintéticos. | Node-RED (fluxo de ingestão) e InfluxDB 2.7 em Docker (bucket `sensores`, tags de origem). |
| **R4** | Garantir resiliência de rede e integridade de leitura por meio de reconexão automática Wi-Fi/MQTT e recuperação gradual pós-falha (5 leituras válidas). | Firmware (`manterWiFi`, `conectarMQTT`, `validarSensorSolo`). |
| **R5** | Proteger o tráfego de telemetria com criptografia TLS e autenticação, além de impedir exposição de segredos no código público. | Broker Mosquitto (porta 8883 + `CERTIFICADO_CA`), Grafana (login) e sanitização do repositório GitHub. |
| **R6** | Disponibilizar painel web claro com indicadores instantâneos (cards de status e alertas visuais) e gráficos históricos/preditivos. | Grafana em Docker (`SmartGrow – Monitoramento Inteligente`). |
| **R7** | Executar modelo preditivo (*Random Forest*) integrado à base temporal para antecipar estresse hídrico com 2 horas de antecedência. | Notebook Python/Scikit-Learn e painel `IA` no Grafana. |
| **R8** | Fornecer diagnóstico local imediato e logs estruturados de operação, falhas de sensor e estado de comunicação. | Display OLED SSD1306 (`atualizarOLED`) e Monitor Serial 115200 bps (`atualizarSerial`). |

---

## 4. Arquitetura

O sistema segue uma arquitetura híbrida **Edge-to-Cloud**, na qual a aquisição de sensores, o controle crítico de irrigação e as travas de segurança executam localmente no ESP32-S3, enquanto a telemetria criptografada alimenta uma pilha de microsserviços conteinerizados em **Docker** na **Oracle Cloud Infrastructure (OCI)**.

| Camada | Componentes |
| :--- | :--- |
| **Camada 1 — Dispositivo / Edge (ESP32-S3)** | Sensores HW-103 (GPIO 1), DS18B20 (GPIO 5) e DHT11 (GPIO 4); atuador relé HW-383 + bomba 5V (GPIO 18); display OLED SSD1306 (I2C SDA 8 / SCL 9); firmware C++ com controle por histerese, média móvel, *fail-safe* e cliente `PubSubClient` sobre `WiFiClientSecure`. |
| **Camada 2 — Comunicação e Ingestão (Docker / OCI)** | Rede Wi-Fi 2,4 GHz; protocolo MQTT sobre TLS (porta 8883) autenticado por usuário/senha e certificado raiz (`SmartGrow Root CA`); broker **Eclipse Mosquitto** e fluxos de transformação JSON no **Node-RED** executando em contêineres Docker isolados. |
| **Camada 3 — Persistência, Visualização e IA (Docker / OCI)** | Banco de séries temporais **InfluxDB 2.7** (escolhido pela otimização nativa para telemetria IoT indexada por tempo, alta taxa de escrita e suporte à linguagem Flux); motor de inferência Python (`RandomForestRegressor` com horizonte de +4 passos / 2 horas); interface web em tempo real no **Grafana** (também conteinerizado). |

> *Detalhes de pinagem, diagramas, justificativas de escolha do Docker e InfluxDB 2.7, formato dos payloads JSON, mapeamento dos contêineres e roadmap de evolução constam na Documentação Técnica (`docs/Arquitetura_Pinagem_Documentacao_Tecnica.md`).*

---

## 5. Implementação

### 5.1 Camada 1 — Firmware Embarcado (ESP32-S3)
* **Aquisição não-bloqueante e filtragem:** O firmware utiliza temporizadores baseados em `millis()` (`INTERVALO_LEITURA = 1000 ms`, `INTERVALO_DHT = 2500 ms`, `INTERVALO_DS = 1000 ms` com conversão assíncrona de `200 ms`) para evitar bloqueios na CPU. A leitura analógica de 12 bits do solo realiza uma média de 5 amostras espaçadas por `2000 µs` para mitigar ruído elétrico.
* **Controle por histerese e proteção *fail-safe*:** A bomba é acionada quando `valorUmidade >= 3500` ADC (solo seco) e desligada quando `valorUmidade <= 2700` ADC (solo hidratado), mantendo o estado anterior na zona morta intermediária. Caso a leitura caia para `<= 100` ADC (indicando fio rompido, curto ou desconexão), `falhaSensorSolo` torna-se `true`, o relé é imediatamente colocado em `HIGH` (bomba desligada) e o sistema exige `5` leituras válidas consecutivas antes de liberar novamente a irrigação.
* **Sanitização de dados e credenciais:** Leituras inválidas (`NaN` ou fora da faixa física do DHT11/DS18B20) são convertidas para `"null"` no JSON antes da publicação para não corromper as séries numéricas no InfluxDB. Senhas de Wi-Fi e MQTT são isoladas em constantes de configuração local e removidas antes de qualquer publicação em repositório.

### 5.2 Camada 2 — Comunicação e Orquestração (MQTT/TLS + Node-RED)
* **Conexão e reconexão resiliente:** As rotinas `manterWiFi()` e `conectarMQTT()` verificam o estado da rede sem travar o loop de controle local, aguardando `15000 ms` (`INTERVALO_RECONEXAO`) entre tentativas de reconexão para permitir a negociação DHCP completa em roteadores móveis ou locais.
* **Consolidação de telemetria:** A cada `5000 ms` (`INTERVALO_ENVIO_SENSORES`), a função `publicarDadosSensores()` serializa e publica no tópico `smartgrow/sensores` o objeto JSON contendo `temperatura`, `umidade`, `umidade_solo_adc`, `bomba_ligada` e `falha_sensor_solo`. No Node-RED (rodando em Docker), o nó assinante recebe o payload, valida os tipos e grava os pontos no InfluxDB 2.7.

### 5.3 Camada 3 — Nuvem, Persistência em Séries Temporais e IA (Docker / OCI)
* **Orquestração em contêineres Docker:** Todos os serviços de backend na VM Linux da Oracle Cloud (Mosquitto TLS, Node-RED, InfluxDB 2.7 e Grafana) operam isolados em contêineres Docker interligados por rede interna dedicada, garantindo portabilidade, isolamento de dependências e persistência em volumes mapeados.
* **Banco de dados orientado a séries temporais (InfluxDB 2.7):** O InfluxDB 2.7 foi adotado por ser o paradigma de banco de dados mais adequado para IoT — indexando automaticamente cada leitura por *timestamp* em nanossegundos, oferecendo alta compressão em disco e permitindo consultas temporais rápidas via linguagem Flux (`|> group() |> last()`). Para preservar a integridade científica, os registros reais do hardware e os dados sintéticos usados no treinamento da IA são estritamente separados por *tags* (`origem="esp32_real"` vs. `origem="sintetico"`).
* **Segurança de transporte e modelo preditivo:** O broker Mosquitto aceita conexões apenas na porta `8883` com TLS validado pelo `CERTIFICADO_CA` e autenticação por usuário/senha, enquanto o acesso ao Grafana exige login. O modelo *Random Forest* projeta o valor de `umidade_solo_adc` em $t + 2\text{h}$ (4 passos de 30 minutos).

---

## 6. Metodologia de testes

A verificação do sistema foi conduzida em quatro níveis progressivos, formalizados nos sete casos de teste da **Matriz de Validação Técnica (`CT-01` a `CT-07`, Seção 9.1 da Documentação Técnica)** para validar tanto o determinismo do controle físico quanto a integridade do pipeline em nuvem e da predição por IA.

| Nível | Como foi feito |
| :--- | :--- |
| **Testes sem hardware (Wokwi)** | Modelagem do circuito completo com ESP32-S3, sensor analógico (potenciômetro simulando HW-103), DHT22/DS18B20, display OLED e relé no ambiente Wokwi (`480584167036903425`) para validar pinagem, histerese e bloqueio por falha antes da energização física. |
| **Testes unitários e validação da IA (`CT-07`)** | Validação das funções de leitura, média móvel, histerese e parse JSON no firmware/Node-RED, além de validação cruzada temporal do *Random Forest Regressor* em Python/Colab com série histórica de 90 dias (medindo $R^2$ e $MAE$ no horizonte de +2h). |
| **Bancada e injeção controlada (`CT-01` a `CT-06`)** | Testes físicos dos sensores na bancada (imersão em água, exposição ao ar seco e desconexão de sinal) combinados à injeção controlada de payloads JSON no Node-RED para validar os alertas visuais no Grafana (`Seco`, `Molhado`, `LIGADA`, `DESLIGADA` e `FALHA DETECTADA`). |
| **Campo (Prototipação em cultivo real)** | Implantação do protótipo no aquário de 43L com camada drenante (argila expandida + manta bidim) e cultivo real de mudas de manjericão (*Ocimum basilicum*), acompanhando o desenvolvimento vegetal e a telemetria. |

---

## 7. Resultados

### 7.1 O que foi validado
* **Desempenho preditivo da Inteligência Artificial:** Na validação temporal com horizonte de **+2 horas** (4 passos de 30 minutos), o modelo *Random Forest* alcançou coeficiente de determinação **$R^2 = 0,9103$** (explicando 91,03% da variância da umidade do substrato) e Erro Médio Absoluto **$MAE = 36,80$ unidades ADC** (correspondente a ~3,8% da amplitude operacional de 1000 ADC), superando o critério de aceite estipulado ($R^2 > 0,85$).
* **Resposta de controle e segurança *fail-safe*:** Nos testes de bancada e dashboard (`CT-01` a `CT-05`), o sistema acionou a bomba automaticamente ao cruzar o limiar seco, interrompeu o fluxo ao atingir o limiar úmido e manteve a bomba obrigatoriamente travada em `DESLIGADA` durante a simulação de falha crítica de leitura, exigindo 5 leituras válidas para recuperação.
* **Viabilidade econômica e cultivo real:** O custo total de aquisição de materiais do protótipo foi mantido em **R$ 87,10** (abaixo do teto orçamentário de R$ 300,00), com crescimento saudável e vigoroso das mudas de manjericão no aquário de 43L.

### 7.2 Problemas encontrados e tratados

| Item | Problema | Causa e correção | Validação | Status |
| :--- | :--- | :--- | :--- | :--- |
| **1** | Dashboard Grafana exibia valores estáticos antigos nos cards principais mesmo após novas leituras. | Consultas Flux sem `\|> group()` separavam séries por tag (`origem`), e o firmware ainda publicava apenas texto no tópico `smartgrow/teste`. Adicionado `\|> group() \|> last()` no Grafana e criada `publicarDadosSensores()` enviando JSON em `smartgrow/sensores`. | Verificado via injeção JSON e telemetria serial/OLED com atualização em até 5s. | **Aprovado** |
| **2** | Falha na conexão Wi-Fi do ESP32-S3 ao utilizar roteador portátil de smartphone (`Poco_X7`). | Ponto de acesso configurado na banda de 5 GHz (incompatível com ESP32-S3) e `INTERVALO_RECONEXAO` curto (5s) interrompendo o DHCP. Roteador alterado para **2,4 GHz** e intervalo ajustado para **15s**. | Conexão estabilizada e handshake TLS concluído na porta 8883. | **Aprovado** |
| **3** | Risco de corrupção da série numérica no InfluxDB quando sensores digitais falham pontualmente. | Envio de `NaN` no payload JSON invalidava o parse numérico no Node-RED. Implementada verificação `temperaturaValida`/`umidadeArValida` serializando `"null"` em caso de erro. | Testado com desconexão momentânea do sensor sem quebra do fluxo Node-RED. | **Aprovado** |
| **4** | Divergência entre faixas de calibração ADC usadas na simulação inicial e no sensor físico HW-103. | O sensor físico HW-103 apresentou leitura seca acima de `3500` ADC e úmida abaixo de `2700` ADC, enquanto testes iniciais usaram valores menores. Padronizados os limiares do firmware (`3500`/`2700`/`<=100`). | Validado no Monitor Serial e no display OLED local. | **Aprovado** |

---

## 8. Problemas pendentes de solução

### 8.1 Execução automatizada contínua da inferência de IA na VM Oracle
* **Descrição e evidência coletada até agora:** Atualmente, o modelo *Random Forest* foi treinado, validado em Google Colab e teve suas predições gravadas no InfluxDB 2.7 para exibição no painel `IA` do Grafana ($R^2 = 0,9103$), porém o script Python de inferência ainda é disparado sob demanda e não roda automaticamente em segundo plano a cada 30 minutos com as novas leituras em tempo real.
* **Hipóteses:** A integração contínua depende apenas do agendamento periódico no sistema operacional da VM Oracle (ou disparo via nó `exec` no Node-RED) lendo a janela recente do InfluxDB 2.7 e gravando o ponto previsto com tag `origem="ia_predicao"`.
* **Teste decisivo para confirmar a causa:** Configurar um agendador (`cron` no Linux da VM Oracle) executando o pipeline de inferência a cada 30 minutos por 24 horas e verificar se a curva `Previsão IA (+2h)` avança continuamente no Grafana acompanhando os dados reais sem falhas de autenticação ou memória.

### 8.2 Validação prolongada em ciclo completo de colheita sem intervenção
* **Descrição e evidência coletada até agora:** Os testes de estresse de falha de sensor e extremos de umidade foram validados em sessões controladas de bancada e injeção JSON para evitar risco de alagamento durante demonstrações. Ainda não há registro contínuo de um ciclo agronômico completo (plantio à colheita, ~45 a 60 dias) operando 24/7 sem reinicializações manuais.
* **Hipóteses:** Em operação prolongada em ambiente úmido, o sensor resistivo/capacitivo HW-103 pode sofrer deriva gradual por oxidação dos eletrodos ou compactação do substrato, deslocando os limiares de `3500`/`2700` ADC.
* **Teste decisivo para confirmar a causa:** Manter o protótipo em operação ininterrupta por 30+ dias com a versão unificada do firmware, registrando taxa de disponibilidade (meta $\ge 95\%$), consumo hídrico acumulado e estabilidade da leitura ADC em comparação com pesagem gravimétrica do vaso.

---

## 9. Limitações

* **Limitação de cobertura/desempenho:** O ESP32-S3 opera exclusivamente em redes Wi-Fi de 2,4 GHz e depende de acesso à internet para sincronização com a Oracle Cloud (embora o controle local da bomba continue operando offline).
* **Limitação de plataforma/escala comercial:** O custo realizado de R$ 87,10 refere-se estritamente aos componentes eletrônicos e insumos adquiridos para o protótipo de bancada, reaproveitando o aquário de 43L e itens já disponíveis da dupla; uma versão comercial exigiria gabinete com grau de proteção IP65, fonte industrial, válvula solenoide/bomba dimensionada para área de cultivo e custos de hospedagem em nuvem.
* **Limitação de precisão/exatidão dos dados:** O sensor genérico HW-103 e o DHT11 possuem precisão moderada e sofrem deriva ao longo do tempo devido à oxidação ou compactação do substrato, exigindo recalibração periódica dos limiares ADC.
* **Limitação de segurança conhecida e não corrigida:** Embora o tráfego MQTT utilize TLS 8883 com certificado CA próprio, o dashboard Grafana em ambiente de demonstração local foi acessado via túnel/porta HTTP local (`127.0.0.1:3000`), exigindo proxy reverso HTTPS (Nginx/Let's Encrypt) antes de qualquer exposição pública direta na internet.

---

## 10. Aspectos éticos e legais

* **Conformidade com a LGPD (ausência de dados pessoais):** O **SmartGrow IoT** coleta exclusivamente variáveis ambientais e agronômicas (temperatura, umidade do ar, umidade do substrato e estado operacional de atuadores), não capturando dados pessoais, imagens de indivíduos, localização de terceiros ou informações sensíveis enquadradas na Lei Geral de Proteção de Dados (Lei nº 13.709/2018).
* **Proteção de credenciais e repositório:** Para evitar acesso não autorizado à infraestrutura em nuvem ou à rede local, todas as senhas de Wi-Fi, credenciais do broker MQTT, tokens de API do InfluxDB 2.7 e chaves privadas TLS (`ca.key` e `server.key`) são omitidas do código-fonte público, dos relatórios e das apresentações, sendo bloqueadas pelo arquivo `.gitignore` e substituídas por placeholders genéricos no repositório GitHub.

---

## 11. Conclusão e trabalhos futuros

O **SmartGrow IoT** cumpriu integralmente seu objetivo central e superou o escopo planejado inicialmente, comprovando que é possível construir uma plataforma IoT segura, resiliente, conteinerizada em Docker e de baixo custo (**R$ 87,10** em materiais) capaz de automatizar a irrigação com proteção *fail-safe* na borda e antecipar o estresse hídrico em **2 horas** por meio de Machine Learning ($R^2 = 0,9103$). A validação em bancada, simulação Wokwi, cultivo real de manjericão e testes de estresse no pipeline Oracle Cloud demonstraram a viabilidade técnica da transição de um manejo agrícola reativo para preventivo.

### Próximos passos e *roadmap* de evolução de baixo custo (Seção 10 da Documentação Técnica)
1. **Aplicativo Mobile / PWA com acionamento manual remoto:** Desenvolver interface móvel leve (*Progressive Web App* ou Android) conectada via MQTT/WebSockets (tópico `smartgrow/comandos`) para acompanhar a horta pelo celular e acionar irrigação manual por pulso temporizado (`15s`), mantendo a trava *fail-safe* local como prioridade absoluta *(custo adicional de hardware: R$ 0,00)*.
2. **Perfis de cultivo remotos (NVS) e sensor virtual de nível:** Permitir a seleção de perfis de cultivo no celular (manjericão, alface, tomate-cereja) ajustando remotamente os limiares `LIMITE_LIGA` e `LIMITE_DESLIGA` na memória NVS do ESP32-S3, além de estimar o nível de água restante no reservatório pelo tempo acumulado de bombeamento *(custo adicional de hardware: R$ 0,00)*.
3. **Automação contínua da IA e notificações push:** Configurar execução agendada (`cron` a cada 30 minutos) do script Python na VM Oracle para atualizar continuamente a curva `Previsão IA (+2h)` no InfluxDB 2.7 e ativar alertas push gratuitos no Node-RED (Telegram/WhatsApp) em caso de falha de sensor ou estresse hídrico iminente.
4. **Ensaio de longa duração e robustez física de campo:** Executar teste contínuo de 30 dias em ciclo completo de colheita e, em uma versão comercial de campo, substituir o HW-103 por sensor capacitivo blindado e acondicionar a eletrônica em caixa hermética IP65 com HTTPS no Grafana.

---

## 12. Referências e controle de versão

* **Repositório GitHub (Código-fonte, Fluxos e Documentação):** `https://github.com/janelahos-bit`
* **Simulação de Circuito e Firmware (Wokwi):** `https://wokwi.com/projects/480584167036903425`
* **Documentação complementar do projeto:** `docs/Arquitetura_Pinagem_Documentacao_Tecnica.md` (Versão 4.0) e `docs/Manual_de_uso.md` (Versão 2.0).
* **Dossiê de Planejamento e Requisitos:** *Time 10 — Sistema Inteligente de Cultivo Automatizado (SmartGrow IoT)*, Pós-Graduação em Internet das Coisas, IFSP Câmpus Catanduva, 2026.

| Versão | Data | Autoria | Descrição da alteração |
| :--- | :--- | :--- | :--- |
| **1.0** | Set/2026 | Jane de Godoi Lahos e Vinícius Baldo Rocha | Consolidação inicial do Relatório Técnico (Etapa 4). |
| **2.0** | Out/2026 | Jane de Godoi Lahos e Vinícius Baldo Rocha | Inclusão da arquitetura conteinerizada em Docker, justificativa do InfluxDB 2.7 e detalhamento de hipóteses/testes decisivos na Seção 8. |
| **3.0** | Nov/2026 | Jane de Godoi Lahos e Vinícius Baldo Rocha | Sincronização com a Documentação Técnica v4.0 (Matriz de validação `CT-01` a `CT-07` e *roadmap* de baixo custo com App Mobile/PWA e irrigação remota). |
