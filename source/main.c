/*
 *  Copyright 2026 NXP
 *
 *  SPDX-License-Identifier: BSD-3-Clause
 */

///////////////////////////////////////////////////////////////////////////////
//  Includes
///////////////////////////////////////////////////////////////////////////////

// SDK Included Files
#include "board.h"
#include "fsl_debug_console.h"
#include "wlan_bt_fw.h"
#include "wlan.h"
#include "wifi.h"
#include "wm_net.h"
#include <osa.h>
#if CONFIG_NXP_WIFI_SOFTAP_SUPPORT
#include "dhcp-server.h"
#endif
#include "cli.h"
#include "wifi_ping.h"
#include "iperf.h"
#include "app.h"
#ifndef RW610
#include "wifi_bt_config.h"
#else
#include "fsl_power.h"
#include "fsl_ocotp.h"
#endif
#include "cli_utils.h"
#if CONFIG_HOST_SLEEP
#include "host_sleep.h"
#endif

#if LWIP_IPV4 && LWIP_RAW && LWIP_SOCKET
/* Ethernet Enablement*/
#define ENABLE_ETHERNET
#define ENABLE_WiFi
#define ENABLE_BRIDGE

#ifdef ENABLE_ETHERNET
#include "ping.h"
#include "lwip/netifapi.h"
#include "lwip/tcpip.h"
#include "netif/ethernet.h"
#include "ethernetif.h"
#if ETH_USE_GPIO_ADAPTER
#include "fsl_adapter_gpio.h"
#endif /* ETH_USE_GPIO_ADAPTER */
#include "app.h"
#include "fsl_phy.h"

#ifdef ENABLE_BRIDGE
#include "netif/bridgeif.h"
#include "lwip/etharp.h"
#include "netif/ethernet.h"
#endif

/*******************************************************************************
 * Definitions
 ******************************************************************************/
/* Must be after include of app.h */
#ifndef configMAC_ADDR
#include "fsl_silicon_id.h"
#endif

#ifndef EXAMPLE_NETIF_INIT_FN
/*! @brief Network interface initialization function. */
#define EXAMPLE_NETIF_INIT_FN ethernetif0_init
#endif /* EXAMPLE_NETIF_INIT_FN */

/*! @brief Stack size of the temporary lwIP initialization thread. */
#define INIT_THREAD_STACKSIZE 1024

/*! @brief Priority of the temporary lwIP initialization thread. */
#define INIT_THREAD_PRIO DEFAULT_THREAD_PRIO

/*! @brief Selection of GPIO perihperal and its pin for the reception of PHY interrupts. */
#if ETH_LINK_POLLING_INTERVAL_MS == 0
#if ETH_USE_GPIO_ADAPTER == 0
#error "Interrupt-based link-state detection is enabled but GPIO adapter is not used."
#endif /* ETH_USE_GPIO_ADAPTER */
#ifndef EXAMPLE_PHY_INT_PORT
#if (!defined(BOARD_NETWORK_USE_100M_ENET_PORT) || !BOARD_NETWORK_USE_100M_ENET_PORT) && \
    defined(BOARD_INITENET1GPINS_PHY_INTR_PERIPHERAL)
#define EXAMPLE_PHY_INT_PORT BOARD_INITENET1GPINS_PHY_INTR_PERIPHERAL
#elif defined(BOARD_INITENETPINS_PHY_INTR_PERIPHERAL)
#define EXAMPLE_PHY_INT_PORT BOARD_INITENETPINS_PHY_INTR_PERIPHERAL
#elif defined(BOARD_INITPINS_PHY_INTR_PERIPHERAL)
#define EXAMPLE_PHY_INT_PORT BOARD_INITPINS_PHY_INTR_PERIPHERAL
#else
#error "Interrupt-based link-state detection was enabled on an unsupported board."
#endif
#endif // #ifndef EXAMPLE_PHY_INT_PORT

#ifndef EXAMPLE_PHY_INT_PIN
#if (!defined(BOARD_NETWORK_USE_100M_ENET_PORT) || !BOARD_NETWORK_USE_100M_ENET_PORT) && \
    defined(BOARD_INITENET1GPINS_PHY_INTR_CHANNEL)
#define EXAMPLE_PHY_INT_PIN BOARD_INITENET1GPINS_PHY_INTR_CHANNEL
#elif defined(BOARD_INITENETPINS_PHY_INTR_CHANNEL)
#define EXAMPLE_PHY_INT_PIN BOARD_INITENETPINS_PHY_INTR_CHANNEL
#elif defined(BOARD_INITPINS_PHY_INTR_CHANNEL)
#define EXAMPLE_PHY_INT_PIN BOARD_INITPINS_PHY_INTR_CHANNEL
#else
#error "Interrupt-based link-state detection was enabled on an unsupported board."
#endif
#endif // #ifndef EXAMPLE_PHY_INT_PIN
#endif // #if ETH_LINK_POLLING_INTERVAL_MS == 0

/*******************************************************************************
 * Variables
 ******************************************************************************/

static phy_handle_t phyHandle;
struct netif netif; //Ethernet port netif
#ifdef ENABLE_BRIDGE
static struct netif br_netif; // Bridge netif
#endif

static void print_dhcp_state(void *arg);
/*******************************************************************************
 * Code
 ******************************************************************************/
#ifdef ENABLE_BRIDGE

static void dump_netif(const char *tag, struct netif *n)
{
    PRINTF("\n%s: flags=0x%02x up=%d link=%d hwlen=%u\r\n",
           tag, n->flags, netif_is_up(n),
           ((n->flags & NETIF_FLAG_LINK_UP) ? 1 : 0), n->hwaddr_len);
    PRINTF("\n%s: mac=%02x:%02x:%02x:%02x:%02x:%02x\r\n", tag,
           n->hwaddr[0], n->hwaddr[1], n->hwaddr[2],
           n->hwaddr[3], n->hwaddr[4], n->hwaddr[5]);
    PRINTF("\n%s: linkoutput=%p, input=%p\r\n", tag, (void*)n->linkoutput, (void*)n->input);
}

// Create bridge netif and add Ethernet + Wi-Fi AP ports
static err_t setup_bridge(struct netif *enet_port, struct netif *wifi_port, bool use_dhcp_on_bridge)
{
    // 1) Choose a locally administered bridge MAC (do NOT reuse port MACs)
    //    e.g. 02-AA-12-34-56-78
    bridgeif_initdata_t br_init =
        BRIDGEIF_INITDATA2(/*max_ports*/ 2,
                           /*max_fdb_dynamic*/ 1024,
                           /*max_fdb_static*/ 16,
                           /*MAC*/ 0x12,0x34,0x56,0x78,0x9A,0xBC);

    ip4_addr_t ipaddr, netmask, gw;
    ip4_addr_set_zero(&ipaddr);
    ip4_addr_set_zero(&netmask);
    ip4_addr_set_zero(&gw);

    // 2) Add the bridge netif (this one gets IP)

    /* netifapi_netif_add returns err_t (ERR_OK on success) */
    err_t err = netifapi_netif_add(&br_netif, &ipaddr, &netmask, &gw,
                                   &br_init, bridgeif_init, ethernet_input);
    if (err != ERR_OK) {
        PRINTF("bridgeif: netifapi_netif_add failed (err=%d)\r\n", err);
        return err; // or ERR_IF
    }

    netifapi_netif_set_default(&br_netif);
    netifapi_netif_set_up(&br_netif);


    // 3) Add port netifs to the bridge (ports must have NO IP assigned)
    if (bridgeif_add_port(&br_netif, enet_port) != ERR_OK) {
        PRINTF("bridgeif: add enet port failed\r\n");
        return ERR_IF;
    }
    if (bridgeif_add_port(&br_netif, wifi_port) != ERR_OK) {
        PRINTF("bridgeif: add wifi port failed\r\n");
        return ERR_IF;
    }

    // 4) Run DHCP on the bridge or assign static IP
    if (use_dhcp_on_bridge) {
    	netifapi_dhcp_start(&br_netif);

        PRINTF("\r\n************************************************\r\n");
        PRINTF(" Start DHCP Server for Bridge\r\n");
        PRINTF("************************************************\r\n");

        if (sys_thread_new("print_dhcp", print_dhcp_state, &br_netif, INIT_THREAD_STACKSIZE, INIT_THREAD_PRIO) == NULL)
        {
            LWIP_ASSERT("stack_init(): Task creation failed.", 0);
        }

    } else {
        // Example static IP (adjust to your LAN)
        IP4_ADDR(&ipaddr, configIP_ADDR0, configIP_ADDR1, configIP_ADDR2, configIP_ADDR3);
        IP4_ADDR(&netmask, configNET_MASK0, configNET_MASK1, configNET_MASK2, configNET_MASK3);
        IP4_ADDR(&gw, configGW_ADDR0, configGW_ADDR1, configGW_ADDR2, configGW_ADDR3);

        netifapi_netif_set_addr(&br_netif, &ipaddr, &netmask, &gw);
        netifapi_dhcp_stop(&br_netif);

        PRINTF("\n Bridge IP : %s\r\n", ipaddr_ntoa(&br_netif.ip_addr));
        PRINTF("\n Bridge NM : %s\r\n", ipaddr_ntoa(&br_netif.netmask));
        PRINTF("\n Bridge GW : %s\r\n", ipaddr_ntoa(&br_netif.gw));
    }

    PRINTF("bridgeif: created, ports added, IP configured\r\n");
    dump_netif("BR", &br_netif);
    return ERR_OK;
}
#endif


/*!
 * @brief Prints DHCP status of the interface when it has changed from last status.
 *
 * @param arg pointer to network interface structure
 */
static void print_dhcp_state(void *arg)
{
    struct netif *netif = (struct netif *)arg;
    struct dhcp *dhcp;
    u8_t dhcp_last_state = DHCP_STATE_OFF;

    while (netif_is_up(netif))
    {
        dhcp = netif_dhcp_data(netif);

        if (dhcp == NULL)
        {
            dhcp_last_state = DHCP_STATE_OFF;
        }
        else if (dhcp_last_state != dhcp->state)
        {
            dhcp_last_state = dhcp->state;

            PRINTF(" DHCP state       : ");
            switch (dhcp_last_state)
            {
                case DHCP_STATE_OFF:
                    PRINTF("OFF");
                    break;
                case DHCP_STATE_REQUESTING:
                    PRINTF("REQUESTING");
                    break;
                case DHCP_STATE_INIT:
                    PRINTF("INIT");
                    break;
                case DHCP_STATE_REBOOTING:
                    PRINTF("REBOOTING");
                    break;
                case DHCP_STATE_REBINDING:
                    PRINTF("REBINDING");
                    break;
                case DHCP_STATE_RENEWING:
                    PRINTF("RENEWING");
                    break;
                case DHCP_STATE_SELECTING:
                    PRINTF("SELECTING");
                    break;
                case DHCP_STATE_INFORMING:
                    PRINTF("INFORMING");
                    break;
                case DHCP_STATE_CHECKING:
                    PRINTF("CHECKING");
                    break;
                case DHCP_STATE_BOUND:
                    PRINTF("BOUND");
                    break;
                case DHCP_STATE_BACKING_OFF:
                    PRINTF("BACKING_OFF");
                    break;
                default:
                    PRINTF("%u", dhcp_last_state);
                    assert(0);
                    break;
            }
            PRINTF("\r\n");

            if (dhcp_last_state == DHCP_STATE_BOUND)
            {
                PRINTF("\r\n IPv4 Address     : %s\r\n", ipaddr_ntoa(&netif->ip_addr));
                PRINTF(" IPv4 Subnet mask : %s\r\n", ipaddr_ntoa(&netif->netmask));
                PRINTF(" IPv4 Gateway     : %s\r\n\r\n", ipaddr_ntoa(&netif->gw));
            }
        }

        sys_msleep(20U);
    }

    vTaskDelete(NULL);
}


/*!
 * @brief Initializes lwIP stack.
 */
static void stack_init(void *arg)
{
    ip4_addr_t netif_ipaddr, netif_netmask, netif_gw;
    ethernetif_config_t enet_config = {
        .phyHandle   = &phyHandle,
        .phyAddr     = EXAMPLE_PHY_ADDRESS,
        .phyOps      = EXAMPLE_PHY_OPS,
        .phyResource = EXAMPLE_PHY_RESOURCE,
        .srcClockHz  = EXAMPLE_CLOCK_FREQ,
#ifdef configMAC_ADDR
        .macAddress = configMAC_ADDR,
#endif
#if ETH_USE_GPIO_ADAPTER && (ETH_LINK_POLLING_INTERVAL_MS == 0)
        .phyIntGpio    = EXAMPLE_PHY_INT_PORT,
        .phyIntGpioPin = EXAMPLE_PHY_INT_PIN
#endif
    };

    LWIP_UNUSED_ARG(arg);

    /* Set MAC address. */
#ifndef configMAC_ADDR
    (void)SILICONID_ConvertToMacAddr(&enet_config.macAddress);
#endif

#if ETH_USE_GPIO_ADAPTER
    HAL_GpioPreInit();
#endif /* ETH_USE_GPIO_ADAPTER */

    net_ipv4stack_init();

    netifapi_netif_add(&netif, NULL, NULL, NULL, &enet_config, EXAMPLE_NETIF_INIT_FN, tcpip_input);
    netifapi_netif_set_up(&netif);

    while (ethernetif_wait_linkup(&netif, 5000) != ERR_OK)
    {
        PRINTF("PHY Auto-negotiation failed. Please check the cable connection and link partner setting.\r\n");
    }

    dump_netif("ETH", &netif);
    vTaskDelete(NULL);
}

#endif /*#if ENABLE_ETHERNET*/
/*******************************************************************************
 * Prototypes
 ******************************************************************************/
int wlan_driver_init(void);
#ifndef RW610
#if CONFIG_HOST_SLEEP
int wlan_hs_cli_init(void);
#endif
#endif

/*******************************************************************************
 * Code
 ******************************************************************************/

#if CONFIG_WPS2
#define MAIN_TASK_STACK_SIZE 6000
#else
#define MAIN_TASK_STACK_SIZE 4096
#endif

static void task_main(osa_task_param_t arg);

static OSA_TASK_DEFINE(task_main, WLAN_TASK_PRI_LOW, 1, MAIN_TASK_STACK_SIZE, 0);

OSA_TASK_HANDLE_DEFINE(task_main_Handle);

static void printSeparator(void)
{
    (void)PRINTF("========================================\r\n");
}

/* Callback Function passed to WLAN Connection Manager. The callback function
 * gets called when there are WLAN Events that need to be handled by the
 * application.
 */
int wlan_event_callback(enum wlan_event_reason reason, void *data)
{
    int ret;
    struct wlan_ip_config addr;
    char ssid[IEEEtypes_SSID_SIZE + 1] = {0};
    char ip[16];
    static int auth_fail                      = 0;
#if CONFIG_NXP_WIFI_SOFTAP_SUPPORT
    wlan_uap_client_disassoc_t *disassoc_resp = data;
#endif
    int i;

    switch (reason)
    {
        case WLAN_REASON_INITIALIZED:
            (void)PRINTF("app_cb: WLAN initialized\r\n");
            printSeparator();

            ret = wlan_basic_cli_init();
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to initialize BASIC WLAN CLIs\r\n");
                return 0;
            }

            ret = wlan_cli_init();
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to initialize WLAN CLIs\r\n");
                return 0;
            }
            (void)PRINTF("WLAN CLIs are initialized\r\n");
            printSeparator();

            ret = wlan_enhanced_cli_init();
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to initialize WLAN CLIs\r\n");
                return 0;
            }
            (void)PRINTF("ENHANCED WLAN CLIs are initialized\r\n");
            printSeparator();
#ifdef RW610
#if CONFIG_HOST_SLEEP
            ret = host_sleep_cli_init();
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to initialize WLAN CLIs\r\n");
                return 0;
            }
            (void)PRINTF("HOST SLEEP CLIs are initialized\r\n");
            printSeparator();
#endif
#endif
            ret = ping_cli_init();
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to initialize PING CLI\r\n");
                return 0;
            }

            ret = iperf_cli_init();
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to initialize IPERF CLI\r\n");
                return 0;
            }

#if CONFIG_NXP_WIFI_SOFTAP_SUPPORT
            ret = dhcpd_cli_init();
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to initialize DHCP Server CLI\r\n");
                return 0;
            }
#endif

            (void)PRINTF("CLIs Available:\r\n");
            printSeparator();
            help_command(0, NULL);
            printSeparator();
            break;
        case WLAN_REASON_INITIALIZATION_FAILED:
            (void)PRINTF("app_cb: WLAN: initialization failed\r\n");
            break;
        case WLAN_REASON_AUTH_SUCCESS:
            (void)PRINTF("app_cb: WLAN: authenticated to network\r\n");
            break;
        case WLAN_REASON_SUCCESS:
            (void)PRINTF("app_cb: WLAN: connected to network\r\n");
            ret = wlan_get_address(&addr);
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("failed to get IP address\r\n");
                return 0;
            }

            net_inet_ntoa(addr.ipv4.address, ip);

            ret = wlan_get_current_network_ssid(ssid);
            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to get External AP network\r\n");
                return 0;
            }

            (void)PRINTF("Connected to following BSS:\r\n");
            (void)PRINTF("SSID = [%s]\r\n", ssid);
            if (addr.ipv4.address != 0U)
            {
                (void)PRINTF("IPv4 Address: [%s]\r\n", ip);
            }
#if CONFIG_IPV6
            for (i = 0; i < CONFIG_MAX_IPV6_ADDRESSES; i++)
            {
                if (ip6_addr_isvalid(((int8_t)(addr.ipv6[i].addr_state))) != 0)
                {
                    (void)PRINTF("IPv6 Address: %-13s:\t%s (%s)\r\n",
                                 ipv6_addr_type_to_desc((struct net_ipv6_config *)&addr.ipv6[i]),
                                 inet6_ntoa(addr.ipv6[i].address), ipv6_addr_state_to_desc(addr.ipv6[i].addr_state));
                }
            }
            (void)PRINTF("\r\n");
#endif
            auth_fail = 0;
            break;
        case WLAN_REASON_CONNECT_FAILED:
            (void)PRINTF("app_cb: WLAN: connect failed\r\n");
            break;
        case WLAN_REASON_NETWORK_NOT_FOUND:
            (void)PRINTF("app_cb: WLAN: network not found\r\n");
            break;
        case WLAN_REASON_NETWORK_AUTH_FAILED:
            (void)PRINTF("app_cb: WLAN: network authentication failed\r\n");
            auth_fail++;
            if (auth_fail >= 3)
            {
                (void)PRINTF("Authentication Failed. Disconnecting ... \r\n");
                (void)wlan_disconnect();
                auth_fail = 0;
            }
            break;
        case WLAN_REASON_ADDRESS_SUCCESS:
            (void)PRINTF("network mgr: DHCP new lease\r\n");
            break;
        case WLAN_REASON_ADDRESS_FAILED:
            (void)PRINTF("app_cb: failed to obtain an IP address\r\n");
            break;
        case WLAN_REASON_USER_DISCONNECT:
            (void)PRINTF("app_cb: disconnected\r\n");
            auth_fail = 0;
            break;
        case WLAN_REASON_LINK_LOST:
            (void)PRINTF("app_cb: WLAN: link lost\r\n");
            break;
        case WLAN_REASON_CHAN_SWITCH:
            (void)PRINTF("app_cb: WLAN: channel switch\r\n");
            break;
#if CONFIG_NXP_WIFI_SOFTAP_SUPPORT
        case WLAN_REASON_UAP_SUCCESS:
            (void)PRINTF("app_cb: WLAN: UAP Started\r\n");
            ret = wlan_get_current_uap_network_ssid(ssid);

            if (ret != WM_SUCCESS)
            {
                (void)PRINTF("Failed to get Soft AP network\r\n");
                return 0;
            }

            printSeparator();
            (void)PRINTF("Soft AP \"%s\" started successfully\r\n", ssid);
            printSeparator();

#ifdef ENABLE_BRIDGE
            // For L2 bridging:
            // 1) Stop DHCP server on Wi-Fi AP (ports must have NO IP services)
            dhcp_server_stop();

            // 2) Clear any IP on Wi-Fi AP port (ensure it's L2-only)
            struct netif *uap_if = net_get_uap_handle();

            if (uap_if) {
                ip4_addr_t zero;
                ip4_addr_set_zero(&zero);
                netifapi_netif_set_addr(uap_if, &zero, &zero, &zero);
                // If any DHCP client/server ran on AP, ensure it is stopped.
                netifapi_dhcp_stop(uap_if);
                netifapi_netif_set_up(uap_if); // keep link up for port forwarding
            }

            // 3) Build the bridge and add Ethernet + Wi-Fi ports
            dump_netif("UAP", uap_if);
            if (setup_bridge(&netif, uap_if, /*use_dhcp_on_bridge*/ true) != ERR_OK) {
                PRINTF("bridgeif: setup failed\r\n");
            }
#endif
            printSeparator();
            break;
        case WLAN_REASON_UAP_CLIENT_ASSOC:
            (void)PRINTF("app_cb: WLAN: UAP a Client Associated\r\n");
            printSeparator();
            (void)PRINTF("Client => ");
            print_mac((const char *)data);
            (void)PRINTF("Associated with Soft AP\r\n");
            printSeparator();
            break;
        case WLAN_REASON_UAP_CLIENT_CONN:
            (void)PRINTF("app_cb: WLAN: UAP a Client Connected\r\n");
            printSeparator();
            (void)PRINTF("Client => ");
            print_mac((const char *)data);
            (void)PRINTF("Connected with Soft AP\r\n");
            printSeparator();
            break;
        case WLAN_REASON_UAP_CLIENT_DISSOC:
            printSeparator();
            (void)PRINTF("app_cb: WLAN: UAP a Client Dissociated:");
            (void)PRINTF(" Client MAC => ");
            print_mac((const char *)(disassoc_resp->sta_addr));
            (void)PRINTF(" Reason code => ");
            (void)PRINTF("%d\r\n", disassoc_resp->reason_code);
            printSeparator();
            break;
        case WLAN_REASON_UAP_STOPPED:
            (void)PRINTF("app_cb: WLAN: UAP Stopped\r\n");
            printSeparator();
            (void)PRINTF("Soft AP stopped successfully\r\n");
            printSeparator();

            dhcp_server_stop();

            (void)PRINTF("DHCP Server stopped successfully\r\n");
            printSeparator();
            break;
#endif /* CONFIG_NXP_WIFI_SOFTAP_SUPPORT */
        case WLAN_REASON_PS_ENTER:
            break;
        case WLAN_REASON_PS_EXIT:
            break;
#if CONFIG_SUBSCRIBE_EVENT_SUPPORT
        case WLAN_REASON_RSSI_HIGH:
        case WLAN_REASON_SNR_LOW:
        case WLAN_REASON_SNR_HIGH:
        case WLAN_REASON_MAX_FAIL:
        case WLAN_REASON_BEACON_MISSED:
        case WLAN_REASON_DATA_RSSI_LOW:
        case WLAN_REASON_DATA_RSSI_HIGH:
        case WLAN_REASON_DATA_SNR_LOW:
        case WLAN_REASON_DATA_SNR_HIGH:
        case WLAN_REASON_LINK_QUALITY:
        case WLAN_REASON_PRE_BEACON_LOST:
            break;
#endif
        case WLAN_REASON_FW_HANG:
        case WLAN_REASON_FW_RESET:
            (void)PRINTF("app_cb: WLAN: FW hang Event: %d\r\n", reason);
            break;
        default:
            (void)PRINTF("app_cb: WLAN: Unknown Event: %d\r\n", reason);
            break;
    }
    return 0;
}

int wlan_driver_init(void)
{
    int result = 0;

#if defined(CONFIG_FW_DNLD_ASYNC) && (CONFIG_FW_DNLD_ASYNC == 1)
    result = wlan_init_nb(wlan_fw_bin, wlan_fw_bin_len, wlan_event_callback);
#else
    /* Initialize WIFI Driver */
    result = wlan_init(wlan_fw_bin, wlan_fw_bin_len);

    assert(0 == result);

    result = wlan_start(wlan_event_callback);

    assert(0 == result);
#endif
    return result;
}

#ifndef RW610
#if CONFIG_HOST_SLEEP
static void test_mcu_suspend(int argc, char **argv)
{
    (void)mcu_suspend();
}

static struct cli_command hs_commands[] = {
    {"mcu-suspend", NULL, test_mcu_suspend},
};

int wlan_hs_cli_init(void)
{
    unsigned int i;

    for (i = 0; i < sizeof(hs_commands) / sizeof(struct cli_command); i++)
    {
        if (cli_register_command(&hs_commands[i]) != 0)
        {
            return -1;
        }
    }

    return 0;
}
#endif
#endif

static void task_main(osa_task_param_t arg)
{
    int32_t result = 0;
    (void)result;

    (void)PRINTF("Initialize CLI\r\n");
    printSeparator();

    result = cli_init();

    assert(WM_SUCCESS == result);

#if CONFIG_HOST_SLEEP
#ifndef RW610
    hostsleep_init(wlan_hs_pre_cfg, wlan_hs_post_cfg);
#else
    (void)hostsleep_init();
#endif
#endif

    (void)PRINTF("Initialize WLAN Driver\r\n");
    printSeparator();

    /* Initialize WIFI Driver */
    result = wlan_driver_init();

    assert(WM_SUCCESS == result);

#ifndef RW610
#if CONFIG_HOST_SLEEP
    result = wlan_hs_cli_init();

    assert(WM_SUCCESS == result);
#endif
#endif

    while (true)
    {
        /* wait for interface up */
        OSA_TimeDelay(5000);
    }
}

/*******************************************************************************
 * Prototypes
 ******************************************************************************/
int main(void)
{
    OSA_Init();

    BOARD_InitHardware();
#ifdef RW610
    POWER_PowerOffBle();
#endif

    printSeparator();
    (void)PRINTF("W-Fi Ethernet Bridge Demo\r\n");
    printSeparator();

#ifdef ENABLE_ETHERNET
    /* Initialize lwIP from thread */
    if (sys_thread_new("main", stack_init, NULL, INIT_THREAD_STACKSIZE, INIT_THREAD_PRIO) == NULL)
        LWIP_ASSERT("main(): Task creation failed.", 0);
#endif

#ifdef ENABLE_WiFi
    (void)OSA_TaskCreate((osa_task_handle_t)task_main_Handle, OSA_TASK(task_main), NULL);
#endif
    OSA_Start();

    return 0;
}
#endif
