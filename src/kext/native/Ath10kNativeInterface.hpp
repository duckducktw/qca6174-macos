#pragma once
#include "Ath10kNativeABI.hpp"
#include "Ath10kNativeOps.hpp"
#include <kern/thread_call.h>
class Ath10kPCIDevice;
class Ath10kNativeInterface : public IO80211InfraProtocol {
    OSDeclareDefaultStructors(Ath10kNativeInterface)
public:
    Ath10kPCIDevice *controller=nullptr;
    bool _baseStarted=false;
    ifnet_t _nativeBSDReference=nullptr;
    IOService *_nativeBSDOwner=nullptr;
    bool initWithController(Ath10kPCIDevice *);
    IOReturn prepareBSDInterface(ifnet_t,unsigned int) override;
    bool prepareTerminationNotification();
    IOReturn setPowerState(unsigned long,IOService *) override;
    bool didTerminate(IOService *,IOOptionBits,bool *) override;
    bool finalize(IOOptionBits) override;
    void closePowerAdmission();
    void drainPowerCalls();
    static void terminationThread(thread_call_param_t,thread_call_param_t);
    static IOReturn finalizeBSDAction(OSObject *,void *,void *,void *,void *);
    static IOReturn resumeTerminationAction(OSObject *,void *,void *,void *,void *);
    void releaseTerminationNotification();
    static bool willTerminateNotification(void *,void *,IOService *,IONotifier *);
    bool prepareRegistrationInfo(const IOSkywalkEthernetInterface::RegistrationInfo &);
    void detachRegistrationLoan();
    void stop(IOService *) override;
    void stopBase(IOService *);
    static IOReturn stopBaseAction(OSObject *,void *,void *,void *,void *);
    static IOReturn stopBaseDone(OSObject *,void *,void *,void *,void *);
    static void stopBaseThread(thread_call_param_t,thread_call_param_t);
    void free() override;
    IOReturn deregisterLogicalLink() override;
    IOWorkLoop *getWorkLoop() const override;
    IOReturn perform(AthNativeOp,void *);
#ifdef ATH10K_TAHOE
    IOReturn setMacAddress(mloAddrArray &) override; // leads with the primary MAC
#else
    IOReturn setMacAddress(ether_addr &) override;
#endif
    IOReturn getCHANNEL(apple80211_channel_data* data) override { return perform(AthNativeOp::getCHANNEL,data); }
    IOReturn getPOWERSAVE(apple80211_powersave_data* data) override { return perform(AthNativeOp::getPOWERSAVE,data); }
    IOReturn getTXPOWER(apple80211_txpower_data* data) override { return perform(AthNativeOp::getTXPOWER,data); }
    IOReturn getRATE(apple80211_rate_data* data) override { return perform(AthNativeOp::getRATE,data); }
    IOReturn getOP_MODE(apple80211_opmode_data* data) override { return perform(AthNativeOp::getOP_MODE,data); }
    IOReturn getRSSI(apple80211_rssi_data* data) override { return perform(AthNativeOp::getRSSI,data); }
    IOReturn getSUPPORTED_CHANNELS(apple80211_sup_channel_data* data) override { return perform(AthNativeOp::getSUPPORTED_CHANNELS,data); }
    IOReturn getGUARD_INTERVAL(apple80211_guard_interval_data* data) override { return kIOReturnUnsupported; }
    IOReturn getMCS(apple80211_mcs_data* data) override { return kIOReturnUnsupported; }
    IOReturn getPOWER_DEBUG_INFO(apple80211_power_debug_info* data) override { return kIOReturnUnsupported; }
    IOReturn getHT_CAPABILITY(apple80211_ht_capability* data) override { return perform(AthNativeOp::getHT_CAPABILITY,data); }
    IOReturn getMCS_VHT(apple80211_mcs_vht_data* data) override { return kIOReturnUnsupported; }
    IOReturn getCHANNELS_INFO(apple80211_channels_info* data) override { return perform(AthNativeOp::getCHANNELS_INFO,data); }
    IOReturn getVHT_CAPABILITY(apple80211_vht_capability* data) override { return perform(AthNativeOp::getVHT_CAPABILITY,data); }
    IOReturn getROAM_PROFILE(apple80211_roam_profile_all_bands* data) override { return kIOReturnUnsupported; }
    IOReturn getCHIP_COUNTER_STATS(apple80211_chip_stats* data) override { return kIOReturnUnsupported; }
    IOReturn getDBG_GUARD_TIME_PARAMS(apple80211_dbg_guard_time_params* data) override { return kIOReturnUnsupported; }
    IOReturn getLEAKY_AP_STATS_MODE(apple80211_leaky_ap_setting* data) override { return kIOReturnUnsupported; }
    IOReturn getCOUNTRY_CHANNELS(apple80211_country_channel_data* data) override { return kIOReturnUnsupported; }
    IOReturn getPRIVATE_MAC(apple80211_private_mac_data* data) override { return kIOReturnUnsupported; }
    IOReturn getRANGING_ENABLE(apple80211_ranging_enable_request_t* data) override { return kIOReturnUnsupported; }
    IOReturn getRANGING_START(apple80211_ranging_start_request_t* data) override { return kIOReturnUnsupported; }
    IOReturn getAWDL_RSDB_CAPS(apple80211_rsdb_capability* data) override { return kIOReturnUnsupported; }
    IOReturn getTKO_PARAMS(apple80211_tko_params* data) override { return kIOReturnUnsupported; }
    IOReturn getTKO_DUMP(apple80211_tko_dump* data) override { return kIOReturnUnsupported; }
    IOReturn getHW_SUPPORTED_CHANNELS(apple80211_sup_channel_data* data) override { return perform(AthNativeOp::getHW_SUPPORTED_CHANNELS,data); }
    IOReturn getBTCOEX_PROFILE(apple80211_btcoex_profile* data) override { return kIOReturnUnsupported; }
    IOReturn getBTCOEX_PROFILE_ACTIVE(apple80211_btcoex_profile_active_data* data) override { return kIOReturnUnsupported; }
    IOReturn getTRAP_INFO(apple80211_trap_info_data* data) override { return kIOReturnUnsupported; }
    IOReturn getTHERMAL_INDEX(apple80211_thermal_index_t* data) override { return kIOReturnUnsupported; }
    IOReturn getMAX_NSS_FOR_AP(apple80211_btcoex_max_nss_for_ap_data* data) override { return kIOReturnUnsupported; }
    IOReturn getBTCOEX_2G_CHAIN_DISABLE(apple80211_btcoex_2g_chain_disable* data) override { return kIOReturnUnsupported; }
    IOReturn getPOWER_BUDGET(apple80211_power_budget_t* data) override { return kIOReturnUnsupported; }
    IOReturn getOFFLOAD_TCPKA_ENABLE(apple80211_offload_tcpka_enable_t* data) override { return kIOReturnUnsupported; }
    IOReturn getRANGING_CAPS(apple80211_ranging_capabilities_t* data) override { return kIOReturnUnsupported; }
    IOReturn getLQM_CONFIG(apple80211_lqm_config_t* data) override { return kIOReturnUnsupported; }
    IOReturn getTRAP_CRASHTRACER_MINI_DUMP(apple80211_trap_mini_dump_data* data) override { return kIOReturnUnsupported; }
    IOReturn getBEACON_INFO(apple80211_beacon_info_t* data) override { return perform(AthNativeOp::getBEACON_INFO,data); }
    IOReturn getCHIP_POWER_RANGE(apple80211_chip_power_limit* data) override { return kIOReturnUnsupported; }
    IOReturn getNSS(apple80211_nss_data* data) override { return perform(AthNativeOp::getNSS,data); }
    IOReturn getHW_ADDR(apple80211_hw_mac_address* data) override { return perform(AthNativeOp::getHW_ADDR,data); }
    IOReturn getCHIP_DIAGS(appl80211_chip_diags_data* data) override { return kIOReturnUnsupported; }
    IOReturn getHP2P_CTRL(apple80211_hp2p_ctrl* data) override { return kIOReturnUnsupported; }
    IOReturn getBSS_BLACKLIST(bss_blacklist* data) override { return kIOReturnUnsupported; }
    IOReturn getTXRX_CHAIN_INFO(apple80211_txrx_chain_info* data) override { return kIOReturnUnsupported; }
    IOReturn getMIMO_STATUS(apple80211_mimo_status* data) override { return kIOReturnUnsupported; }
    IOReturn getCUR_PMK(apple80211_pmk* data) override { return kIOReturnUnsupported; }
    IOReturn getDYNSAR_DETAIL(apple80211_dynsar_detail* data) override { return kIOReturnUnsupported; }
    IOReturn getCOUNTRY_CHANNELS_INFO(apple80211_channels_info* data) override { return perform(AthNativeOp::getCOUNTRY_CHANNELS_INFO,data); }
    IOReturn getLQM_SUMMARY(apple80211_lqm_summary* data) override { return kIOReturnUnsupported; }
    IOReturn getSLOW_WIFI_FEATURE_ENABLED(apple80211_slow_wifi_feature_enabled* data) override { return kIOReturnUnsupported; }
    IOReturn getTIMESYNC_INFO(apple80211_timesync_info* data) override { return kIOReturnUnsupported; }
    IOReturn getSENSING_DATA(apple80211_sensing_data_t* data) override { return kIOReturnUnsupported; }
    IOReturn getWCL_FW_HOT_CHANNELS(apple80211_fw_hot_channels* data) override { return kIOReturnUnsupported; }
    IOReturn getWCL_LOW_LATENCY_INFO(apple80211_low_latency_info* data) override { return perform(AthNativeOp::getWCL_LOW_LATENCY_INFO,data); }
    IOReturn getWCL_BSS_INFO(apple80211_beacon_msg* data) override { return perform(AthNativeOp::getWCL_BSS_INFO,data); }
    IOReturn getWCL_TRAFFIC_COUNTERS(apple80211_wcl_traffic_counters* data) override { return perform(AthNativeOp::getWCL_TRAFFIC_COUNTERS,data); }
    IOReturn getWCL_GET_TX_BLANKING_STATUS(unsigned int* data) override { return kIOReturnUnsupported; }
    IOReturn getHE_COUNTERS(apple80211_he_counters_ctl* data) override { return kIOReturnUnsupported; }
    IOReturn getWCL_CHANNELS_INFO(apple80211ChannelInfo* data) override { return perform(AthNativeOp::getWCL_CHANNELS_INFO,data); }
    IOReturn getRSN_XE(apple80211_rsn_xe_data* data) override { return kIOReturnUnsupported; }
    IOReturn getSIB_COEX_STATUS(apple80211_sib_coex_status* data) override { return kIOReturnUnsupported; }
#ifndef ATH10K_TAHOE
    IOReturn getWIFI_BT_5G_POLICY(apple80211_wifi_bt_5g_policy_t* data) override { return kIOReturnUnsupported; }
#else
    IOReturn getSMARTCCA_OPMODE(apple80211_smartcca_opmode* data) override { return kIOReturnUnsupported; }
    IOReturn getLQM_STATISTICS(apple80211_lqm_statistics* data) override { return kIOReturnUnsupported; }
    IOReturn getHE_CAPABILITY(apple80211_he_capability* data) override { return kIOReturnUnsupported; }
    IOReturn getDEVICE_ORIENTATION(apple80211_device_orientation* data) override { return kIOReturnUnsupported; }
    IOReturn getACCESSORY_STATE(apple80211_device_accessory_info* data) override { return kIOReturnUnsupported; }
    IOReturn getP2P_DEVICE_CAPABILITY(apple80211_p2p_device_capability* data) override { return kIOReturnUnsupported; }
    IOReturn getPOWERTABLE_VERSION(apple80211_powertable_version_data* data) override { return kIOReturnUnsupported; }
    IOReturn setBTCOEX_EXT_PROFILE(apple80211_btcoex_ext_profile* data) override { return kIOReturnUnsupported; }
    IOReturn setDEVICE_ORIENTATION(apple80211_device_orientation* data) override { return kIOReturnUnsupported; }
    IOReturn setACCESSORY_STATE(apple80211_device_accessory_info* data) override { return kIOReturnUnsupported; }
    IOReturn setOS_ELIGIBILITY(apple80211_os_eligibility* data) override { return kIOReturnUnsupported; }
    IOReturn setTX_MODE_CONFIG(apple80211_tx_mode_config* data) override { return kIOReturnUnsupported; }
    IOReturn setMITIGATE_INTERFERENCE(apple80211_mitigate_interference* data) override { return kIOReturnUnsupported; }
#endif
    IOReturn getWCL_EXTENDED_BSS_INFO(apple80211_extended_bss_info* data) override { return perform(AthNativeOp::getWCL_EXTENDED_BSS_INFO,data); }
    IOReturn getWCL_LOW_LATENCY_INFO_STATS(apple80211_wcl_low_latency_stats* data) override { return kIOReturnUnsupported; }
    IOReturn getWCL_BGSCAN_CACHE_RESULT(apple80211_bgscan_cached_network_data_list* data) override { return kIOReturnUnsupported; }
    IOReturn getWCL_WNM_OFFLOAD(apple80211_wcl_wnm_offload_t* data) override { return kIOReturnUnsupported; }
    IOReturn getWIFI_NOISE_PER_ANT(apple80211_noise_per_ant_t* data) override { return kIOReturnUnsupported; }
    IOReturn getFW_CLOCK_INFO(apple80211_fw_clock_info* data) override { return kIOReturnUnsupported; }
    IOReturn getTIMESYNC_STATS(apple80211_timesync_stats* data) override { return kIOReturnUnsupported; }
    IOReturn getSYSTEM_SLEEP_CONFIG(apple80211_system_sleep_config* data) override { return kIOReturnUnsupported; }
    IOReturn setCIPHER_KEY(apple80211_key* data) override { return kIOReturnUnsupported; }
    IOReturn setCHANNEL(apple80211_channel_data* data) override { return kIOReturnUnsupported; }
    IOReturn setPOWERSAVE(apple80211_powersave_data* data) override { return perform(AthNativeOp::setPOWERSAVE,data); }
    IOReturn setTXPOWER(apple80211_txpower_data* data) override { return kIOReturnUnsupported; }
    IOReturn setRATE(apple80211_rate_data* data) override { return kIOReturnUnsupported; }
    IOReturn setIBSS_MODE(apple80211_network_data* data) override { return kIOReturnUnsupported; }
    IOReturn setAP_MODE(apple80211_apmode_data* data) override { return kIOReturnUnsupported; }
    IOReturn setIE(apple80211_ie_data* data) override { return kIOReturnUnsupported; }
    IOReturn setWOW_TEST(apple80211_wow_test_data* data) override { return kIOReturnUnsupported; }
    IOReturn setCLEAR_PMKSA_CACHE(void* data) override { return perform(AthNativeOp::setCLEAR_PMKSA_CACHE,data); }
    IOReturn setVIRTUAL_IF_CREATE(apple80211_virt_if_create_data* data) override { return kIOReturnUnsupported; }
    IOReturn setHT_CAPABILITY(apple80211_ht_capability* data) override { return kIOReturnUnsupported; }
    IOReturn setOFFLOAD_ARP(apple80211_offload_arp_data* data) override { return kIOReturnUnsupported; }
    IOReturn setOFFLOAD_NDP(apple80211_offload_ndp_data* data) override { return kIOReturnUnsupported; }
    IOReturn setGAS_REQ(apple80211_gas_query_t* data) override { return kIOReturnUnsupported; }
    IOReturn setVHT_CAPABILITY(apple80211_vht_capability* data) override { return kIOReturnUnsupported; }
    IOReturn setROAM_PROFILE(apple80211_roam_profile_all_bands* data) override { return kIOReturnUnsupported; }
    IOReturn setDBG_GUARD_TIME_PARAMS(apple80211_dbg_guard_time_params* data) override { return kIOReturnUnsupported; }
    IOReturn setLEAKY_AP_STATS_MODE(apple80211_leaky_ap_setting* data) override { return kIOReturnUnsupported; }
    IOReturn setPRIVATE_MAC(apple80211_private_mac_data* data) override { return kIOReturnUnsupported; }
    IOReturn setRESET_CHIP(apple80211_reset_command* data) override { return kIOReturnUnsupported; }
    IOReturn setCRASH(apple80211_crash_command* data) override { return kIOReturnUnsupported; }
    IOReturn setRANGING_ENABLE(apple80211_ranging_enable_request_t* data) override { return kIOReturnUnsupported; }
    IOReturn setRANGING_START(apple80211_ranging_start_request_t* data) override { return kIOReturnUnsupported; }
    IOReturn setRANGING_AUTHENTICATE(apple80211_ranging_authenticate_request_t* data) override { return kIOReturnUnsupported; }
    IOReturn setTKO_PARAMS(apple80211_tko_params* data) override { return kIOReturnUnsupported; }
    IOReturn setBTCOEX_PROFILE(apple80211_btcoex_profile* data) override { return kIOReturnUnsupported; }
    IOReturn setBTCOEX_PROFILE_ACTIVE(apple80211_btcoex_profile_active_data* data) override { return kIOReturnUnsupported; }
    IOReturn setTHERMAL_INDEX(apple80211_thermal_index_t* data) override { return kIOReturnUnsupported; }
    IOReturn setBTCOEX_2G_CHAIN_DISABLE(apple80211_btcoex_2g_chain_disable* data) override { return kIOReturnUnsupported; }
    IOReturn setPOWER_BUDGET(apple80211_power_budget_t* data) override { return kIOReturnUnsupported; }
    IOReturn setOFFLOAD_TCPKA_ENABLE(apple80211_offload_tcpka_enable_t* data) override { return kIOReturnUnsupported; }
    IOReturn setLQM_CONFIG(apple80211_lqm_config_t* data) override { return kIOReturnUnsupported; }
    IOReturn setDYNAMIC_RSSI_WINDOW_CONFIG(apple80211_dynamic_rssi_window_config* data) override { return kIOReturnUnsupported; }
    IOReturn setUSB_HOST_NOTIFICATION(apple80211_usb_host_notification_data* data) override { return kIOReturnUnsupported; }
    IOReturn setHP2P_CTRL(apple80211_hp2p_ctrl* data) override { return kIOReturnUnsupported; }
    IOReturn setBSS_BLACKLIST(bss_blacklist* data) override { return kIOReturnUnsupported; }
    IOReturn setSET_PROPERTY(apple80211_set_property_unserialized_data* data) override { return kIOReturnUnsupported; }
    IOReturn setROAM_CACHE_UPDATE(apple80211_roam_cache_data* data) override { return kIOReturnUnsupported; }
    IOReturn setPM_MODE(apple80211_pm_mode* data) override { return kIOReturnUnsupported; }
    IOReturn setSET_WIFI_ASSERTION_STATE(apple80211_wifi_assertion_data* data) override { return kIOReturnUnsupported; }
    IOReturn setREALTIME_QOS_MSCS(apple80211_state_data* data) override { return kIOReturnUnsupported; }
    IOReturn setSENSING_ENABLE(apple80211_sensing_enable_t* data) override { return kIOReturnUnsupported; }
    IOReturn setSENSING_DISABLE(apple80211_sensing_disable_t* data) override { return kIOReturnUnsupported; }
#ifndef ATH10K_TAHOE
    IOReturn set6G_MODE(apple80211_6G_mode* data) override { return kIOReturnUnsupported; }
#endif
    IOReturn setWCL_LEAVE_NETWORK(apple80211_leave_network* data) override { return perform(AthNativeOp::setWCL_LEAVE_NETWORK,data); }
    IOReturn setWCL_REASSOC(apple80211_reassoc* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_SET_ROAM_LOCK(apple80211_set_roam_lock* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_LEGACY_ROAM_PROFILE_CONFIG(apple80211_legacy_roam_profile_config* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_ROAM_PROFILE_CONFIG(apple80211_roam_profile_config* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_ROAM_USER_CACHE(apple80211_user_roam_cache* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_SCAN_ABORT(void* data) override { return perform(AthNativeOp::setWCL_SCAN_ABORT,data); }
    IOReturn setWCL_REAL_TIME_MODE(apple80211_wcl_real_time_mode* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_ARP_MODE(apple80211_wcl_arp_mode* data) override { return kIOReturnUnsupported; }
#ifdef ATH10K_TAHOE
    IOReturn setWCL_JOIN_ABORT(apple80211_wcl_abort_join* data) override
#else
    IOReturn setWCL_JOIN_ABORT(void* data) override
#endif
        { return perform(AthNativeOp::setWCL_JOIN_ABORT,data); }
    IOReturn setWCL_TRIGGER_CC(triggerCC* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_SCAN_REQ(apple80211ScanRequest* data) override { return perform(AthNativeOp::setWCL_SCAN_REQ,data); }
    IOReturn setWCL_ASSOCIATE(apple80211AssocCandidates* data) override { return perform(AthNativeOp::setWCL_ASSOCIATE,data); }
    IOReturn setWCL_QOS_PARAMS(apple80211_wcl_qos_params* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_LINK_UP_DONE(void* data) override { return perform(AthNativeOp::setWCL_LINK_UP_DONE,data); }
    IOReturn setWCL_SET_SCAN_HOME_AWAY_TIME(scanHomeAndAwayTime* data) override { return perform(AthNativeOp::setWCL_SCAN_TIMING,data); }
    IOReturn setVOICE_IND_STATE(apple80211_voice_ind_state* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_LINK_STATE_UPDATE(apple80211_wcl_update_link_state* data) override { return perform(AthNativeOp::setWCL_LINK_STATE_UPDATE,data); }
    IOReturn setRSN_XE(apple80211_rsn_xe_data* data) override { return kIOReturnUnsupported; }
#ifndef ATH10K_TAHOE
    IOReturn setWIFI_BT_5G_POLICY(apple80211_wifi_bt_5g_policy_t* data) override { return kIOReturnUnsupported; }
#endif
    IOReturn setWCL_ULOFDMA_STATE(apple80211_wcl_ulofdma_state* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_ACTION_FRAME(apple80211_wcl_action_frame* data) override { return kIOReturnUnsupported; }
    IOReturn setGAS_ABORT(void* data) override { return kIOReturnUnsupported; }
    IOReturn setOS_FEATURE_FLAGS(apple80211_feature_flags* data) override { return kIOReturnUnsupported; }
    IOReturn setDHCP_RENEWAL_DATA(apple80211_dhcp_renewal_data* data) override { return kIOReturnUnsupported; }
    IOReturn setBATTERY_POWERSAVE_CONFIG(apple80211_battery_ps_config* data) override { return kIOReturnUnsupported; }
    IOReturn setMIMO_CONFIG(apple80211_mimo_config* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_CONFIG_BG_MOTIONPROFILE(apple80211_bg_motion_profile* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_CONFIG_BG_NETWORK(apple80211_bg_network* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_CONFIG_BGSCAN(apple80211_bg_scan* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_CONFIG_BG_PARAMS(apple80211_bg_params* data) override { return kIOReturnUnsupported; }
    IOReturn setPOWER_PROFILE(apple80211_power_profile* data) override { return kIOReturnUnsupported; }
    IOReturn setHEARTBEAT(void* data) override { return kIOReturnUnsupported; }
    IOReturn setINTERFACE_SETTING(apple80211_interface_setting* data) override { return kIOReturnUnsupported; }
    IOReturn setBYPASS_TX_POWER_CAP(apple80211_bypass_tx_power_cap* data) override { return kIOReturnUnsupported; }
    IOReturn setFACETIME_WIFICALLING_PARAMS(apple80211_facetime_wificalling_params* data) override { return kIOReturnUnsupported; }
    IOReturn setIPV4_PARAMS(apple80211_ipv4_params* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_WNM_OPS(apple80211_wcl_wnm_config_t* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_WNM_OFFLOAD(apple80211_wcl_wnm_offload_t* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_LIMITED_AGGREGATION(apple80211_limited_aggregation_config* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_BCN_MUTE_CONFIG(apple80211_bcn_mute_config* data) override { return kIOReturnUnsupported; }
    IOReturn setEAP_FILTER_CONFIG(apple80211_eap_filter_config* data) override { return kIOReturnUnsupported; }
    IOReturn setWOW_LOW_POWER_MODE(apple80211_wow_low_power_mode* data) override { return kIOReturnUnsupported; }
    IOReturn setDUAL_POWER_MODE(apple80211_dual_power_mode_params* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_UPDATE_FAST_LANE(apple80211_fastlane* data) override { return perform(AthNativeOp::setWCL_FAST_LANE,data); }
    IOReturn setWCL_ASSOCIATED_SLEEP(apple80211_associated_sleep_config* data) override { return kIOReturnUnsupported; }
    IOReturn setCONGESTION_CTRL_IND(apple80211_congestion_control_indication* data) override { return kIOReturnUnsupported; }
    IOReturn setSTAND_ALONE_MODE_STATE(apple80211_standalone_state* data) override { return kIOReturnUnsupported; }
    IOReturn setIPV6_PARAMS(apple80211_ipv6_params* data) override { return kIOReturnUnsupported; }
    IOReturn setINFRA_ENUMERATED(apple80211_infra_enumerated* data) override { return perform(AthNativeOp::InfraEnumerated,data); }
    IOReturn setLMTPC_CONFIG(apple80211_lmtpc_config* data) override { return kIOReturnUnsupported; }
    IOReturn setTRAFFIC_ENG_PARAMS(apple80211_traffic_eng_params* data) override { return kIOReturnUnsupported; }
    IOReturn setLE_SCAN_PARAM(apple80211_le_scan_params* data) override { return kIOReturnUnsupported; }
    IOReturn setTIMESYNC_GPIO(apple80211_timesync_gpio* data) override { return kIOReturnUnsupported; }
    IOReturn setHOST_CLOCK_INFO(apple80211_host_clock_info* data) override { return kIOReturnUnsupported; }
    IOReturn setFW_CLOCK_SOURCE(apple80211_fw_clock_source* data) override { return kIOReturnUnsupported; }
    IOReturn setTIMESYNC_TX_POLICY(apple80211_timesync_tx_policy* data) override { return kIOReturnUnsupported; }
    IOReturn setTIMESYNC_RX_POLICY(apple80211_timesync_rx_policy* data) override { return kIOReturnUnsupported; }
    IOReturn setTIMESTAMPING_EN(apple80211_timestamping_en* data) override { return kIOReturnUnsupported; }
    IOReturn setWCL_SOI_CONFIG(appl80211_sleep_on_inactivity_config* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_TIME_SHARING_WIFI_ENH(apple80211_mws_time_sharing* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_WIFI_TYPE_7_BITMAP_WIFI_ENH(apple80211_mws_wifi_channel_bitmap* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_COEX_BITMAP_WIFI_ENH(apple80211_mws_wifi_channel_bitmap* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_DISABLE_OCL_BITMAP_WIFI_ENH(apple80211_mws_wifi_channel_bitmap* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_RFEM_CONFIG_WIFI_ENH(apple80211_mws_rfem_config* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_ASSOC_PROTECTION_BITMAP_WIFI_ENH(apple80211_mws_wifi_channel_bitmap* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_SCAN_FREQ_WIFI_ENH(apple80211_mws_scan_freq* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_SCAN_FREQ_MODE_WIFI_ENH(apple80211_mws_scan_freq_mode* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_CONDITION_ID_BITMAP_WIFI_ENH(apple80211_mws_condition_id_config* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_ANTENNA_SELECTION_WIFI_ENH(apple80211_mws_antenna_selection* data) override { return kIOReturnUnsupported; }
    IOReturn setNDD_REQ(apple80211_ndd_data* data) override { return kIOReturnUnsupported; }
    IOReturn setDBRG_ENTROPY(apple80211_drbg_entropy* data) override { return kIOReturnUnsupported; }
    IOReturn setSDB_ENABLE(apple80211_sdb_enable* data) override { return kIOReturnUnsupported; }
    IOReturn setMWS_ACCESSORY_POWER_LIMIT_WIFI_ENH(apple80211_mws_accessory_power_limit* data) override { return kIOReturnUnsupported; }
private:
    // Borrow only the prefix of the framework-owned Ethernet registration.
    // Its typed owner outlives stop/deregister and releases it in base free().
    IOSkywalkNetworkInterface::RegistrationInfo *_registrationLoan=nullptr;
    IONotifier *_terminationNotifier=nullptr;
    IOLock *_terminationLock=nullptr;
    thread_call_t _terminationCall=nullptr;
    UInt32 _nativePowerCalls=0;
    bool _powerAdmissionClosed=false,_terminationRequested=false;
    bool _terminationScheduled=false,_terminationPMStopped=false,_terminationCompleted=false;
    IOService *_terminationProvider=nullptr;
    IOOptionBits _terminationOptions=0;
    bool _terminationFinalizePending=false;
    IOOptionBits _terminationFinalizeOptions=0;

};
