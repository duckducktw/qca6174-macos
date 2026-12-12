#include "Ath10kPCIDevice.hpp"
#include "Ath10kInPlace.hpp"
#include <libkern/OSAtomic.h>

// "No suspend pending" is as admissible as the PM dispatcher's admitted-on state
// (2). This VM never produces the power notification that promotes _powerIOBlock to
// 2, so requiring powerRestartAllowed() alone made every rematch refuse (measured:
// the runtime-stop hook fired, Ath10kRuntimeRestarts=1, and nothing else happened).
void Ath10kPCIDevice::queueWakeRecovery()
{
    // The power dispatcher owns the producer barrier. Read scheduler state
    // under its lock; all detailed hardware checks happen on radio below.
    auto note=[&](const char *why){
        if(IOService *probe=getProvider()){char v[96];
            snprintf(v,sizeof(v),"lock=%u started=%u call=%u stopping=%u block=%u budget=ok (%s)",
                _deferredProbeLock?1u:0u,_deferredProbeStarted?1u:0u,_wakeRecoveryCall?1u:0u,
                _deferredProbeStopping?1u:0u,static_cast<unsigned>(_powerIOBlock),why);
            probe->setProperty("Ath10kWakeRecoveryWhy",v);}
    };
    // -ath10knowake: leave the radio stopped after sleep instead of terminating
    // and rematching the driver. WiFi then needs a reboot; a safety switch only.
    int disabled=0;
    if(PE_parse_boot_argn("-ath10knowake",&disabled,sizeof(disabled))){note("boot-arg");return;}
    if(!_deferredProbeLock){note("no-lock");return;}
    if(!(powerRestartAllowed() || !powerIOBlocked())){note("power-blocked");return;}
    IOLockLock(_deferredProbeLock);
    if(!_deferredProbeStopping && _deferredProbeStarted && _wakeRecoveryCall &&
       (powerRestartAllowed() || !powerIOBlocked())){
        ++_wakeRecoveryGeneration;
        if(!_wakeRecoveryPending){
            _wakeRecoveryPending=true;retain();thread_call_enter(_wakeRecoveryCall);
        }
    } else {
        note("inner-gate");
    }
    IOLockUnlock(_deferredProbeLock);
}
IOReturn Ath10kPCIDevice::prepareWakeRecovery(OSObject *owner,void *output,void *,void *,void *)
{
    auto self=OSDynamicCast(Ath10kPCIDevice,owner);
    if(!self || !output)return kIOReturnBadArgument;
    if(!(self->powerRestartAllowed() || !self->powerIOBlocked()) || !self->_deferredProbeStarted || self->isInactive() || self->_reprobeRequested || !self->_pci || self->_pci->isInactive() ||
       self->_systemSuspended || !self->_power.deviceOn || self->_power.rootSleeping || !self->_power.needsRestart)
        return kIOReturnNotReady;
    if(self->_dmaQuarantine || self->_wmiLive.active || self->_runtimeActive || self->_runtimeInterruptsEnabled ||
       self->_irqRegistered || self->_irqEnabled || self->_intxConfigChanged ||
       (self->_aspmDisableAttempted && !self->_aspmRestoreSucceeded) ||
       (self->_pcieParityAttempted && !self->_pcieParityRestored)){
        self->setProperty("Ath10kWakeRecovery","retirement-not-verified");return kIOReturnNotReady;
    }
    // Linearization point. A sleep/off queued before this changes the same
    // word and vetoes recovery. After commit, retirement is irreversible and
    // the new instance must obey its parent's current power permission.
    if(!OSCompareAndSwap(2,3,&self->_powerIOBlock))return kIOReturnAborted;
    self->_reprobeRequested=true;
    self->_pci->retain();*static_cast<IOService **>(output)=self->_pci;
    return kIOReturnSuccess;
}
#ifdef ATH10K_NATIVE
// In-place wake recovery: rebuild the firmware instance behind the existing
// IO80211 interface. Terminating the driver instead leaves airportd holding a
// user client of the dead interface, and WiFi stays unavailable until airportd
// is restarted. Runs in the wake thread call with _probePowerLock held, so a
// sleep which arrives meanwhile raises the atomic block, then waits for us.
IOReturn Ath10kPCIDevice::resumeEligibleAction(OSObject *owner,void *output,void *,void *,void *)
{
    auto self=OSDynamicCast(Ath10kPCIDevice,owner);
    if(!self || !output)return kIOReturnBadArgument;
    auto &eligible=*static_cast<bool *>(output);eligible=false;
    if(!self->powerRestartAllowed() || !self->_deferredProbeStarted || self->isInactive() || self->_reprobeRequested ||
       self->_nativeStopping || !self->_nativeStarted || !self->_nativeInterface || !self->_networkInterface ||
       !self->_pci || self->_pci->isInactive() || self->_systemSuspended || !self->_power.deviceOn ||
       self->_power.rootSleeping || !self->_power.needsRestart || self->_nativeMACActive || self->_nativeMACWaiting)
        return kIOReturnNotReady;
    if(self->_dmaQuarantine || self->_wmiLive.active || self->_runtimeActive || self->_runtimeInterruptsEnabled ||
       self->_irqRegistered || self->_irqEnabled || self->_intxConfigChanged ||
       (self->_aspmDisableAttempted && !self->_aspmRestoreSucceeded) ||
       (self->_pcieParityAttempted && !self->_pcieParityRestored))
        return kIOReturnNotReady;
    self->_nativeResetRequested=true;
    self->requestNativeService();
    eligible=true;return kIOReturnSuccess;
}
IOReturn Ath10kPCIDevice::resumeResetAction(OSObject *owner,void *,void *,void *,void *)
{
    auto self=OSDynamicCast(Ath10kPCIDevice,owner);
    if(!self)return kIOReturnBadArgument;
    self->resetNativeForResume();
    // Keep what the network stack configured once; it is not sent again.
    const auto multicast=self->_connection.multicast;
    const bool powerSave=self->_connection.radio.requestedPS;
    const UInt32 misses=self->_connection.beaconMisses,timeout=self->_connection.beaconTimeoutMs;
    Ath10k::wipeConnectionSecrets(self->_connection);
    Ath10kHardwareState *state=self;
    state->~Ath10kHardwareState();
    ::new (Ath10kInPlaceTag{},static_cast<void *>(state)) Ath10kHardwareState();
    self->_connection.multicast=multicast;
    self->_nativeSkipSweep=true;
    self->_connection.radio.requestedPS=powerSave;
    self->_connection.beaconMisses=misses;self->_connection.beaconTimeoutMs=timeout;
    // A sleep queued since eligibility changes this word and vetoes the probe.
    return OSCompareAndSwap(2,0,&self->_powerIOBlock)?kIOReturnSuccess:kIOReturnAborted;
}
IOReturn Ath10kPCIDevice::resumeArmAction(OSObject *owner,void *,void *,void *,void *)
{
    auto self=OSDynamicCast(Ath10kPCIDevice,owner);
    if(!self)return kIOReturnBadArgument;
    self->_resuming=false;
    if(self->powerIOBlocked())return kIOReturnAborted;
    if(!self->_wmiLive.active || self->_dmaQuarantine)return kIOReturnError;
    const IOReturn result=controlWMIRuntime(self,nullptr,nullptr,nullptr,nullptr);
    if(result!=kIOReturnSuccess)return result;
    self->_power.needsRestart=false;self->_power.status="active";
    self->announceNativeResume();
    self->publishPowerState();
    return kIOReturnSuccess;
}
IOReturn Ath10kPCIDevice::resumeFailedAction(OSObject *owner,void *,void *,void *,void *)
{
    auto self=OSDynamicCast(Ath10kPCIDevice,owner);
    if(!self)return kIOReturnBadArgument;
    // Latch first: the runtime-stop hook must not queue a second recovery.
    self->_reprobeRequested=true;self->_resuming=false;
    self->endWMIRuntime("wake-resume-failed");
    self->blockPowerIOForTermination();
    return kIOReturnSuccess;
}
Ath10kPCIDevice::ResumeResult Ath10kPCIDevice::resumeInPlace()
{
    auto *loop=getWorkLoop();
    bool eligible=false;
    if(!loop || loop->runAction(resumeEligibleAction,this,&eligible)!=kIOReturnSuccess || !eligible)
        return ResumeResult::Unavailable;
    IOService *provider=_pci;
    provider->setProperty("Ath10kRecoveryPhase","wake-resume-started");
    // Let WCL take the link-down and abort events of the old instance first.
    for(UInt32 i=0;i<200 && (_nativeResetRequested || nativeEventsPending()) && powerRestartAllowed();++i)IOSleep(10);
    provider->setProperty("Ath10kResumeEventsDrained",!_nativeResetRequested && !nativeEventsPending());
    if(!powerRestartAllowed())return ResumeResult::Interrupted;

    // Same order as stop(), except that PCI stays open and the interface lives.
    _resuming=true;
    releaseWMIRuntime();
    releaseRXReserve();
    if(!stopDMAForRelease() || _dmaQuarantine){
        provider->setProperty("Ath10kRecoveryPhase","wake-resume-dma-blocked");
        _resuming=false;return ResumeResult::Unavailable;
    }
    restorePCIeBringupParity();
    releaseHardwareBuffers();
    _regs.detach();
    unmapBAR0();
    restoreOwnedPCICommand();
    if(loop->runAction(resumeResetAction,this)!=kIOReturnSuccess){
        _resuming=false;return ResumeResult::Interrupted;
    }
    const char *failure="powered-pci";
    if(preparePoweredPCI()){
        failure="dma-mapper";
        if(prepareDeviceDMAMapper()){
            failure="ce-rings";
            if(allocateCERings()){
                failure="target-probe";
                if(probeTarget() && _wmiLive.active){
                    failure="network";
                    if(prepareNetwork())failure=nullptr;
                }
            }
        }
    }
    publishDiagnosticProperties();
    if(!failure){
        const IOReturn armed=loop->runAction(resumeArmAction,this);
        if(armed==kIOReturnSuccess){
            provider->setProperty("Ath10kRecoveryPhase","wake-resumed");
            IOLog("Ath10kMac: WAKE RESUME complete, interface kept\n");
            return ResumeResult::Resumed;
        }
        failure="arm";
    }
    if(powerIOBlocked()){
        // Going back to sleep. The waiting suspend quiesces what was started.
        _resuming=false;
        provider->setProperty("Ath10kRecoveryPhase","wake-resume-interrupted");
        return ResumeResult::Interrupted;
    }
    IOLog("Ath10kMac: WAKE RESUME failed at %s\n",failure);
    provider->setProperty("Ath10kResumeFailure",failure);
    loop->runAction(resumeFailedAction,this);
    return ResumeResult::Failed;
}
#endif
void Ath10kPCIDevice::wakeRecoveryCall(thread_call_param_t context,thread_call_param_t)
{
    auto self=static_cast<Ath10kPCIDevice *>(context);
    IOLockLock(self->_deferredProbeLock);
    const auto generation=self->_wakeRecoveryGeneration;
    const bool stopping=self->_deferredProbeStopping;
    IOLockUnlock(self->_deferredProbeLock);
    IOService *provider=nullptr;
    if(!stopping){
        IOLockLock(self->_probePowerLock);
        bool rematch=true;
#ifdef ATH10K_NATIVE
        // -ath10krematch: always use the old terminate/rematch recovery.
        int forced=0;
        if(!PE_parse_boot_argn("-ath10krematch",&forced,sizeof(forced)) && self->powerRestartAllowed()){
            const auto result=self->resumeInPlace();
            rematch=result==ResumeResult::Unavailable;
            if(result==ResumeResult::Failed){self->_pci->retain();provider=self->_pci;}
        }
#endif
        if(rematch)if(auto loop=self->getWorkLoop())loop->runAction(prepareWakeRecovery,self,&provider);
        IOLockUnlock(self->_probePowerLock);
    }
    IOLockLock(self->_deferredProbeLock);
    if(!provider && !self->_deferredProbeStopping && generation!=self->_wakeRecoveryGeneration &&
       (self->powerRestartAllowed() || !self->powerIOBlocked())){
        // A new eligible wake arrived while this attempt was pending. Transfer
        // the existing job reference to the resubmitted ONCE callback.
        thread_call_enter(self->_wakeRecoveryCall);IOLockUnlock(self->_deferredProbeLock);return;
    }
    // Hand cancellation ownership off BEFORE terminate can invoke stop. Stop
    // may free this call, but the callback owns self until its final release.
    self->_wakeRecoveryPending=false;
    IOLockWakeup(self->_deferredProbeLock,&self->_wakeRecoveryPending,false);
    IOLockUnlock(self->_deferredProbeLock);
    if(provider){
        provider->setProperty("Ath10kRecoveryPhase","wake-rematch-requested");
        if(!self->terminate(kIOServiceRequired))
            provider->setProperty("Ath10kRecoveryPhase","wake-terminate-rejected");
        provider->release();
    }
    self->release(); // No access to self or the thread call after this point.
}
void Ath10kPCIDevice::cancelWakeRecovery()
{
    if(!_deferredProbeLock)return;
    IOLockLock(_deferredProbeLock);_deferredProbeStopping=true;
    bool releaseJob=false;
    if(_wakeRecoveryCall && thread_call_cancel(_wakeRecoveryCall) && _wakeRecoveryPending){
        _wakeRecoveryPending=false;releaseJob=true;
    }
    while(_wakeRecoveryPending)IOLockSleep(_deferredProbeLock,&_wakeRecoveryPending,THREAD_UNINT);
    auto call=_wakeRecoveryCall;_wakeRecoveryCall=nullptr;
    IOLockUnlock(_deferredProbeLock);
    if(call)thread_call_free(call);
    if(releaseJob)release(); // May destroy this object; no later access.
}

// Direct recovery for a runtime stop.
//
// The sleep/wake rematch path (queueWakeRecovery -> prepareWakeRecovery) refuses
// without the PM dispatcher's admitted-on state, and this VM never produces it, so a
// stopped runtime stayed stopped even after the hook reported
// Ath10kRuntimeRestart="requested" (measured v310-v312). This path does what
// requestDeviceRestart() does - latch the intent, terminate, let IOKit rematch the
// PCI device - but without the app-path and PM gates, and off the work loop so
// stop() can never release a gate that is still executing.
void Ath10kPCIDevice::runtimeRecoverCall(thread_call_param_t context, thread_call_param_t)
{
    auto *self = static_cast<Ath10kPCIDevice *>(context);
    if (self == nullptr) return;
    if (self->_deferredProbeStopping || self->_systemSuspended) return;
    if (self->_wmiLive.active) return;                 // already rebuilt
    if (self->_pci == nullptr || self->_pci->isInactive()) return;
    self->_reprobeRequested = true;
    self->_power.needsRestart = true;
    IOService *probe = self->getProvider();
    if (probe != nullptr) probe->setProperty("Ath10kRecoveryPhase", "runtime-terminate-requested");
    if (!self->terminate(kIOServiceRequired)) {
        self->_reprobeRequested = false;
        if (probe != nullptr) probe->setProperty("Ath10kRecoveryPhase", "runtime-terminate-rejected");
    }
}
