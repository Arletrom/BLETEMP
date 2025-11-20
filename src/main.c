/*
----------------------------------------------------------------------------------------------------------------------------------------
                       		 UNIVERSIDAD POPULAR AUTONOMA DEL ESTADO DE PUEBLA

					SISTEMAS EMBEBIDOS EN TIEMPO REAL 

                           	 	PRACTICA  #3 BLE: Notifiable & Readable

                                      		  ALUMNOS:
                      			 DIEGO ARMANDO AMARO ASTETE
                      			 IAN RAZIEL RECOBA DIAZ
                    			 ARLETTE ESMERALDA PEREZ ROMERO 

						PROFESOR 
					JOSE MIGUEL GUTIERREZ RAMIREZ
					      Fecha de entrega
					        19/11/2025



-------------------------------------------------------------------------------------------------------------------------------------- */


/* * *********************************************************
Sample code to get communicate Microbit V2 with nrf Connect
This code is only for educational purposes
The code have more libraries than necessary due to future implementations
My device name is called "microbio" check out prj.conf to change the name
* ** ** * * * * * * * * * * * * * * * * * * * * * * * * * */

#include <zephyr/kernel.h>
#include <zephyr/bluetooth/bluetooth.h>
#include <zephyr/bluetooth/gatt.h>
#include <zephyr/bluetooth/hci.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <zephyr/drivers/sensor.h>
#include <zephyr/display/mb_display.h>

LOG_MODULE_REGISTER(BLE, LOG_LEVEL_INF); // LOG_INF y LOG_ERR sustituyen a printk

// En esta seccion  generamos la interrupción para botón A (sw0)
#define BUTTON_A_NODE DT_ALIAS(sw0)
static const struct gpio_dt_spec bA= GPIO_DT_SPEC_GET(BUTTON_A_NODE, gpios);
static struct gpio_callback button_a_cb;
//-------------------------------------------------------------------------------------------------
// En esta seccion  generamos la interrupción para botón B (sw1)
#define BUTTON_B_NODE DT_ALIAS(sw1)
static const struct gpio_dt_spec bB= GPIO_DT_SPEC_GET(BUTTON_B_NODE, gpios);
static struct gpio_callback button_b_cb;
//------------------------------------------------------------------------------------------------------------
static void button_pressed(const struct device *dev, struct gpio_callback *cb,
                             uint32_t pins);
//static void button_pressedB(const struct device *dev, struct gpio_callback *cb,
  //                           uint32_t pins);
//---------------------------------------------------------------------------------------------------------------
// Se define el UUID, pregunten(me) que little-endian y big-endian
// Importante, los UUID deben coincidir con los de la seccion GATT
static const struct bt_data ad[] = {
    // Zephyr soporta BLE pero no soporta BR/EDR
    BT_DATA_BYTES(BT_DATA_FLAGS, (BT_LE_AD_GENERAL | BT_LE_AD_NO_BREDR)),
    // El UUID esta espejeado para la transmisión
    BT_DATA_BYTES(BT_DATA_UUID128_ALL,
        0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12,
        0xf0, 0xde, 0xbc, 0x9a, 0x78, 0x56, 0x34, 0x12)
        //CAMBIAR VALORES
};

// Para que aparezca el nombre correcto cuando se haga el scanning
static const struct bt_data sd[] = {
    // El nombre esta definido en el prj.conf
    BT_DATA(BT_DATA_NAME_COMPLETE, CONFIG_BT_DEVICE_NAME, sizeof(CONFIG_BT_DEVICE_NAME) - 1),
};

static const struct bt_le_adv_param adv_params = {
    // Parametros de conexion, intervalos minimos y maximos.
    .options = BT_LE_ADV_OPT_CONN,
    .interval_min = BT_GAP_ADV_FAST_INT_MIN_2,
    .interval_max = BT_GAP_ADV_FAST_INT_MAX_2,
};


//--------------------------------------------------------------------------------------------------------------------------
// BLE: caracteristica
static uint8_t value_a = 0;
static uint8_t value_b = 0;
static uint8_t value = 0;


static struct bt_conn *current_conn;

//---------------------------------SE AGREGOOO-----------------------------------------------------------------------
static ssize_t read_button_value(struct bt_conn *conn, const struct bt_gatt_attr *attr,
                                 void *buf, uint16_t len, uint16_t offset)
{
    const uint8_t *value_ptr = attr->user_data;
   
    return bt_gatt_attr_read(conn, attr, buf, len, offset, value_ptr, sizeof(*value_ptr));
}
//------------------------------------------------------------------------------------------------------------------------
// Habiltación de la notificación
// Pregunta(me) que hace el '?'
static void button_a_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    LOG_INF("Notificationes boton A%s", value == BT_GATT_CCC_NOTIFY ? "habilitadas" : "deshabilitadas");
}
static void button_b_ccc_cfg_changed(const struct bt_gatt_attr *attr, uint16_t value)
{
    LOG_INF("Notificationes boton B%s", value == BT_GATT_CCC_NOTIFY ? "habilitadas" : "deshabilitadas");
}
//-------------------------------------------------------------------------------------------------------
// GATT
BT_GATT_SERVICE_DEFINE(button_svc,
    // UUID es igual que en la definicion de UUIDs
    BT_GATT_PRIMARY_SERVICE(BT_UUID_DECLARE_128(
        0xf0,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12, //  8 bytes inferiores
        0xf0,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12)), // 8 bytes superiores
       
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(
        // Este UUID es ligeramente distinto, en lugar de f0 comienza con f1
        // Recuerda que esta espejeado, asi que en realidad termina con f1
        0xf1,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12,
        0xf0,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12),
        BT_GATT_CHRC_NOTIFY,
        BT_GATT_PERM_NONE,
        NULL, NULL, &value_a),
          BT_GATT_CCC(button_a_ccc_cfg_changed,
                BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
       
        BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(
        // Este UUID es ligeramente distinto, en lugar de f0 comienza con f1
        // Recuerda que esta espejeado, asi que en realidad termina con f1
        0xf2,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12,
        0xf0,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12),
        BT_GATT_CHRC_NOTIFY,
        BT_GATT_PERM_NONE,
        NULL, NULL, &value_b),  
 
    BT_GATT_CCC(button_b_ccc_cfg_changed,
    BT_GATT_PERM_READ | BT_GATT_PERM_WRITE),
  // ------------------------------------------------------------------------NUEVO F3 PARA TEMPERATURA  
    BT_GATT_CHARACTERISTIC(BT_UUID_DECLARE_128(
        // Este UUID es ligeramente distinto, en lugar de f0 comienza con f1
        // Recuerda que esta espejeado, asi que en realidad termina con f1
        0xf3,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12,
        0xf0,0xde,0xbc,0x9a,0x78,0x56,0x34,0x12),
        BT_GATT_CHRC_READ,
        BT_GATT_PERM_READ,
        read_button_value, NULL, &value),  
 
    BT_GATT_CCC(button_b_ccc_cfg_changed,
    BT_GATT_PERM_READ | BT_GATT_PERM_WRITE)
    //------------------------------------------------------------------------------------------------------------------------
);


// Funciones (callbacks) de la conexion, ¿donde se estan llamando?
static void connected(struct bt_conn *conn, uint8_t err)
{
    if (err) {
        LOG_ERR("Hay un fallo en la conexion:( (err %u)", err);
    } else {
        current_conn = bt_conn_ref(conn);
        LOG_INF("Conectado :) ");
    }
}

static void disconnected(struct bt_conn *conn, uint8_t reason)
{
    LOG_INF("Se desconectó por... (razon # %u)", reason);
    if (current_conn) {
        bt_conn_unref(current_conn);
        current_conn = NULL;
    }
    // Reinicia el advertising (Anda de migajero el BLE)
    int ret = bt_le_adv_start(&adv_params, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
    if (ret) {
        LOG_ERR("No se puedo reiniciar el advertising (err %d)", ret);
    } else {
        LOG_INF("Se logra sin problema el advertising");
    }
}

BT_CONN_CB_DEFINE(conn_callbacks) = {
    .connected = connected,
    .disconnected = disconnected,
};
//_---------------------------------------------------------------------------------
// ISR del buton A y B
static void button_pressed(const struct device *dev, struct gpio_callback *cb,
                             uint32_t pins)
//-------------------------------ciclo if (REVISARRRR)
{
if (BIT(bA.pin) & pins){

    value_a++;
    LOG_INF("Boton A presionado %d veces.", value_a);

    // Avisar al telefono que hubo un cambio
    if (current_conn) {
        bt_gatt_notify(current_conn, &button_svc.attrs[2], &value_a, sizeof(value_a));
    } else {
        LOG_INF("No hay cliente que reciba");
    }
}
if (BIT(bB.pin) & pins){

    value_b++;
    LOG_INF("Boton B presionado %d veces.", value_b);

    // Avisar al telefono que hubo un cambio
    if (current_conn) {
        bt_gatt_notify(current_conn, &button_svc.attrs[4], &value_b, sizeof(value_b));
    } else {
        LOG_INF("No hay cliente que reciba");
    }
}
}


const struct device *temp_dev;
struct sensor_value temperature;
int T1, T2;
char Ts[16];
struct mb_display *disp;


// Programa Principal
int main(void)
{
    int ret;
    disp = mb_display_get();
    LOG_INF("...Inicializacion del BLE...");

    // Revision del GPIO
    if (!device_is_ready(bA.port)) {
        LOG_ERR("El GPIOA del boton no inicio");
        return 0;
    }
    if (!device_is_ready(bB.port)) {
        LOG_ERR("El GPIOB del boton no inicio");
        return 0;
    }

    // Configuracion del boton A como entrada PULL UP y set de la interrupcion
    ret = gpio_pin_configure_dt(&bA, GPIO_INPUT | GPIO_PULL_UP);
    if (ret < 0) return 0;

    gpio_init_callback(&button_a_cb, button_pressed, BIT(bA.pin));
    gpio_add_callback(bA.port, &button_a_cb);
    gpio_pin_interrupt_configure_dt(&bA, GPIO_INT_EDGE_TO_ACTIVE);
    //________________________________________________________________________
   
    ret = gpio_pin_configure_dt(&bB, GPIO_INPUT | GPIO_PULL_UP);
     if (ret < 0) return 0;
    gpio_init_callback(&button_b_cb, button_pressed, BIT(bB.pin));
    gpio_add_callback(bB.port, &button_b_cb);
    gpio_pin_interrupt_configure_dt(&bB, GPIO_INT_EDGE_TO_ACTIVE);
   

    // Habilitar el BLE
    ret = bt_enable(NULL);
    if (ret) {
        LOG_ERR("No funciono el BLE :( (err %d)", ret);
        return 0;
    }
    LOG_INF("Bluetooth OK");
   

    // Permitir que el BLE sea visible
    ret = bt_le_adv_start(&adv_params, ad, ARRAY_SIZE(ad), sd, ARRAY_SIZE(sd));
    if (ret) {
        LOG_ERR("El Advertising no fue posible :( (err %d)", ret);
        return 0;
    }
    LOG_INF("El Advertising funciona, busca a: %s", CONFIG_BT_DEVICE_NAME);
    
    LOG_INF("Inicializar Sensor de Temperatura");
    // Activar el sensor de temperatura del chip nordic
    temp_dev = DEVICE_DT_GET_ANY(nordic_nrf_temp);
    if (!device_is_ready(temp_dev)) {
        LOG_ERR("Hubo un fallo en el sensor");
    }
    while (1) {
        ret = sensor_sample_fetch(temp_dev);
        if (ret) {
            LOG_ERR("Error (%d) en el sensor", ret);
            k_sleep(K_SECONDS(1));
            continue;
        }

        ret = sensor_channel_get(temp_dev, SENSOR_CHAN_DIE_TEMP, &temperature);
        if (ret) {
            LOG_ERR("Error (%d) en el sensor", ret);
        } else {
            
            T1=temperature.val1;
            T2=temperature.val2;
            value=T1+T2/1000;
            LOG_INF("Temperatura: %d °C", value);
            snprintf(Ts, sizeof(Ts), "%d.02%d °C", T1, T2/10000);
            mb_display_print(disp, MB_DISPLAY_MODE_SCROLL, 0.5 *MSEC_PER_SEC, "%s C",Ts);
        }

        k_sleep(K_SECONDS(2));
    }
    return 0;    
   
}
