# SmartGrow IoT · Manual de Uso

**Como ligar, parear, coletar, sincronizar e interpretar o sistema**

* **Projeto:** Sistema inteligente de baixo custo para monitoramento microclimático, irrigação automática segura (histerese + *fail-safe*) e previsão de umidade do solo (+2h).
* **Autores do projeto:** Jane de Godoi Lahos e Vinícius Baldo Rocha

---

## 1. Antes de começar

### 1.1 O que o aparelho/sistema faz
O **SmartGrow IoT** mede continuamente a temperatura, a umidade do ar e a umidade da terra do seu cultivo, ligando e desligando a bomba de água automaticamente apenas quando a planta realmente precisa. Além disso, ele trava a bomba por segurança caso o sensor de solo se solte ou falhe, mostra tudo na hora em uma telinha OLED no aparelho e envia os dados pela internet para um painel no celular ou computador com previsão de quando a terra vai secar nas próximas 2 horas.

### 1.2 Uso responsável

> **Leia antes de usar**
> * **Segurança elétrica e água:** Nunca mergulhe a placa ESP32-S3, o display OLED ou o módulo relé na água. Apenas a mini bomba submersa e a ponta de medição do sensor de solo devem ter contato com umidade.
> * **Privacidade e credenciais (LGPD):** Este sistema coleta apenas dados ambientais do cultivo (temperatura e umidade) e não captura dados pessoais. Ao compartilhar prints do painel ou arquivos de configuração com terceiros, nunca divulgue sua senha de Wi-Fi, senha do broker MQTT ou tokens de acesso ao banco de dados.

### 1.3 O que você precisa
* **Item de hardware 1 — Kit SmartGrow:** Controlador ESP32-S3 N16R8 montado com sensor de umidade do solo (HW-103), sensor de temperatura (DS18B20), sensor de umidade do ar (DHT11), display OLED 0,96", módulo relé 5V e mini bomba submersa com mangueira.
* **Item de hardware 2 — Estrutura e energia:** Recipiente/canteiro com drenagem (argila expandida + manta bidim + substrato), reservatório com água limpa para a bomba, fonte de alimentação 5V 2A e rede Wi-Fi de **2,4 GHz**.
* **Item opcional/visualização — Acesso ao painel:** Computador ou smartphone com navegador web moderno (Chrome, Edge ou Safari) e credenciais de acesso ao painel Grafana hospedado em Docker na nuvem Oracle.

---

## 2. Primeira vez: instalar e parear

### 2.1 Instalar o aplicativo/software
1. **Gravação do firmware no ESP32-S3:** Instale a **Arduino IDE** (versão 2.x) e o pacote de placas **ESP32 by Espressif Systems** (`v3.3.12`). Pelo Gerenciador de Bibliotecas, instale: `Adafruit GFX`, `Adafruit SSD1306`, `DHT sensor library`, `OneWire`, `DallasTemperature` e `PubSubClient`. Abra o arquivo `SmartGrow_com_WiFi_MQTT_TLS.ino`, selecione a placa **ESP32S3 Dev Module** (com `USB CDC On Boot: Enabled`) e clique em **Carregar (Upload)**.
2. **Acesso ao painel web (Grafana):** Não é necessário instalar aplicativo nativo no celular. Basta abrir o navegador web e acessar o endereço do servidor Grafana hospedado em Docker na nuvem Oracle (`http://<IP-DO-SERVIDOR>:3000` ou `http://127.0.0.1:3000` via túnel SSH local).

### 2.2 Parear/conectar o dispositivo
1. **Passo 1 — Configurar credenciais e rede:** Antes de gravar o código no ESP32-S3, preencha o nome da sua rede Wi-Fi (`WIFI_SSID`), a senha (`WIFI_PASSWORD`) e a senha do servidor MQTT (`MQTT_PASSWORD`) na seção `2A` do firmware. *Importante:* se estiver usando o roteador de um smartphone, configure a **Banda AP** em **`2,4 GHz`** (o ESP32-S3 não conecta em redes 5 GHz).
2. **Passo 2 — Ligar e identificar o dispositivo:** Conecte o cabo USB ou fonte 5V ao ESP32-S3. O display OLED acenderá imediatamente exibindo `"SMART GROW - Inicializando..."`.
3. **Passo 3 — Confirmar que a conexão funcionou:** No Monitor Serial da Arduino IDE (`115200 baud`), aguarde a mensagem `"Conectando ao MQTT/TLS... CONECTADO!"` seguida de `"MQTT: dados dos sensores enviados!"`. No Grafana, os cards atualizarão automaticamente em até 5 segundos.

### 2.3 Permissões e acessos do sistema

| Permissão / Acesso | Para que serve |
| :--- | :--- |
| **Wi-Fi 2,4 GHz (WPA2)** | Permite que o ESP32-S3 envie os dados dos sensores para a nuvem Oracle. *(Opcional para irrigação básica: se o Wi-Fi cair, o controle automático da bomba continua funcionando localmente).* |
| **Usuário/Senha MQTT + Certificado CA** | Autentica o ESP32-S3 no broker criptografado (porta `8883`), impedindo que dispositivos estranhos enviem comandos ou dados falsos para o sistema. |
| **Login do Grafana** | Restringe o acesso ao painel de monitoramento, histórico e exportação de dados apenas a operadores autorizados. |

---

## 3. Usando em campo / em operação

### 3.1 Roteiro de uso
1. **Passo 1 — Posicionar o dispositivo e sensores:** Insira a haste do sensor de umidade do solo verticalmente no substrato próximo à raiz da planta (sem submergir a parte superior com componentes eletrônicos). Posicione o sensor DS18B20 e o DHT11 em local arejado próximo à copa das plantas.
2. **Passo 2 — Iniciar a coleta/operação:** Certifique-se de que a mini bomba submersa esteja totalmente coberta pela água no reservatório antes de energizar o sistema, evitando que ela trabalhe a seco.
3. **Passo 3 — O que conferir durante o uso:** Observe no display OLED local (ou no Grafana) se os valores de Solo, Temperatura e Umidade do ar estão atualizando a cada segundo e se o status do sensor aparece como `OK`.
4. **Passo 4 — Como encerrar/sincronizar ao final:** Confira diariamente o nível de água do reservatório e aguarde ao menos 5 segundos após a última irrigação antes de desligar o equipamento para garantir a sincronização com o banco.

> **Importante sobre limites operacionais e segurança (*Fail-Safe*)**
> * **Histerese de irrigação:** A bomba liga apenas quando a leitura do solo atinge **`3500` ADC ou mais** (terra seca) e desliga ao atingir **`2700` ADC ou menos** (terra hidratada). Entre `2701` e `3499`, ela mantém o estado atual para evitar liga-desliga constante.
> * **Trava contra alagamento:** Se o sensor de solo se desconectar ou marcar **`100` ADC ou menos**, o aparelho entra em modo de segurança (`BLOQUEADA`), desliga a bomba na hora e só libera novamente após **5 leituras válidas consecutivas**.

### 3.2 Lendo o display/interface

Exemplo da tela OLED local em operação normal:
```text
SMART GROW
----------------
Solo: 2850
Bomba: DESLIGADA
Temp: 29.5 C
Umid. ar: 58.0 %
Sensor solo: OK
```

| Linha / Indicador | Significado |
| :--- | :--- |
| **`Solo: [valor]`** | Leitura bruta de umidade do substrato (`0` a `4095`). Valores altos (`>= 3500`) indicam solo seco; valores baixos (`<= 2700`) indicam solo úmido. |
| **`Bomba: [estado]`** | **`LIGADA`**: irrigando no momento; **`DESLIGADA`**: solo hidratado ou em espera; **`BLOQUEADA`**: irrigação travada por falha no sensor. |
| **`Temp: [valor] C`** | Temperatura atual medida pelo sensor DS18B20. Se exibir **`ERRO`**, verifique o fio de sinal do sensor (`GPIO 5`). |
| **`Umid. ar: [valor] %`** | Umidade relativa do ar medida pelo DHT11. Se exibir **`ERRO`**, aguarde o próximo ciclo de 2,5s ou confira a conexão (`GPIO 4`). |
| **`Sensor solo: [estado]`** | **`OK`**: sensor operando dentro da faixa física; **`FALHA`**: leitura anômala (`<= 100`), bomba travada por segurança. |

---

## 4. Sincronizar / Transferir dados

### 4.1 Sincronização manual
Não é necessário apertar botões físicos para transferir dados. Caso queira forçar uma atualização imediata após ajustar o sensor na terra, aguarde **5 segundos** (ciclo de envio MQTT) e clique no botão **Atualizar** (ícone de setas circulares no canto superior direito do Grafana). Para confirmar que a transferência funcionou, verifique se os cards **Temperatura Atual** e **Umidade do Solo - Status** refletem os mesmos números exibidos no display OLED.

### 4.2 Rotina automática
* **Coleta e atuação local:** Executada automaticamente a cada **1 segundo** no ESP32-S3 (mesmo sem internet).
* **Envio para a nuvem:** Executado automaticamente a cada **5 segundos** sempre que o Wi-Fi estiver conectado.
* **Atualização da tela web:** O dashboard Grafana atualiza os painéis automaticamente a cada **5 segundos** (`5s` configurado no seletor superior direito).

---

## 5. Usando o aplicativo/interface (Dashboard Grafana)

| Recurso | Como usar |
| :--- | :--- |
| **Cards de Status Instantâneo** | Localizados no topo e centro da tela (`Temperatura Atual`, `Umidade do Ar`, `Umidade do Solo - Status`, `Estado da Bomba` e `Falha do Sensor de Solo`). Mudam de cor automaticamente (verde = normal/molhado; vermelho = seco/falha detectada). |
| **Seletor de Período e Filtros** | No canto superior direito, selecione o intervalo de visualização (ex.: `Últimas 6 horas` para acompanhar o dia atual ou `Últimos 90 dias` para ver todo o histórico) e mantenha a taxa de atualização em `5s`. |
| **Gráficos Históricos e IA** | Os painéis históricos permitem clicar e arrastar o mouse para dar zoom. No canto inferior direito, o painel `IA` compara a linha azul (`Umidade Real ADC`) com a linha laranja (`Previsão IA +2h`). |
| **Exportar dados (CSV)** | Clique nos três pontinhos (`⋮`) no canto superior direito de qualquer gráfico histórico $\rightarrow$ **Inspecionar $\rightarrow$ Dados $\rightarrow$ Baixar CSV** para exportar as colunas `_time`, `_field` e `_value`. |

---

## 6. Envio a serviço externo / nuvem

O envio para a nuvem Oracle (OCI) é ativado automaticamente assim que o ESP32-S3 se conecta à rede Wi-Fi cadastrada no firmware. A cada 5 segundos, o dispositivo envia exclusivamente um pequeno pacote JSON contendo 5 valores técnicos: temperatura, umidade do ar, umidade do solo em ADC, estado da bomba (`true`/`false`) e estado de falha do sensor (`true`/`false`). Nenhuma informação pessoal é transmitida. Para testar a conexão no servidor, abra o fluxo do Node-RED e clique na aba **Debug** (ícone de inseto à direita); a chegada contínua de mensagens no tópico `smartgrow/sensores` confirma que a ponte com o **InfluxDB 2.7** está ativa.

---

## 7. Desligar e guardar

1. **Passo 1 — Garantir que os dados foram sincronizados:** Aguarde pelo menos **5 segundos** após a última leitura ou irrigação para que o último estado (`Bomba: DESLIGADA`) seja gravado no banco de dados InfluxDB 2.7.
2. **Passo 2 — Desconectar:** Feche a aba do navegador (Grafana) e aguarde a conclusão de qualquer ciclo ativo de bomba.
3. **Passo 3 — Desligar a alimentação e guardar:** Desconecte a fonte 5V / cabo USB do ESP32-S3 e da alimentação da bomba. Retire o sensor de solo do substrato, limpe-o suavemente com pano seco (sem molhar os circuitos superiores) e guarde em local seco.
4. **Lembrete de cuidado com dados sensíveis:** Antes de exportar o código-fonte ou backups de configuração para pen drives ou repositórios online, confirme que as constantes `WIFI_SSID`, `WIFI_PASSWORD` e `MQTT_PASSWORD` estejam limpas, remetendo à seção 1.2.

---

## 8. Problemas comuns

| O que acontece | O que fazer |
| :--- | :--- |
| **O display OLED mostra `Bomba: BLOQUEADA` e `Sensor solo: FALHA`, e a bomba não liga mesmo com a terra seca.** | O sistema detectou leitura abaixo do mínimo seguro (`<= 100` ADC). Verifique se o fio de sinal do sensor de solo (`GPIO 1`) não escapou ou rompeu. Assim que reconectar, aguarde 5 segundos (5 leituras válidas) para o sistema destravar sozinho. |
| **O aparelho funciona no OLED, mas os números no Grafana não mudam.** | 1) Confira se o ponto de acesso Wi-Fi está operando em **2,4 GHz** (o ESP32-S3 não conecta em 5 GHz).<br>2) No topo direito do Grafana, verifique se a atualização automática está marcada em **`5s`**. |
| **O display OLED não acende ao ligar o cabo USB.** | Verifique a alimentação de 5V e confirme se os pinos I2C do display estão firmes nos pinos corretos do ESP32-S3 (**SDA no `GPIO 8`** e **SCL no `GPIO 9`**). |
| **A bomba faz barulho ou o relé estala, mas não sai água na mangueira.** | Verifique se o nível de água do reservatório cobre totalmente a entrada da mini bomba submersa e se a mangueira não está dobrada ou obstruída por substrato. |