#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view licenses_runtime = R"JS(import {fields,TimeRange} from "./streaming.js";
import {core} from "./tvmedia.js";
import {PSDKEventDispatcher} from "./tvtimeline.js";

// The trusted host owns all parsing, authentication, storage and license decisions.
// A browser without an installed provider cannot grant access to protected media.
const providerError=()=>Object.assign(new Error("No compatible license provider installed"),{code:3344});
export function licenseServices({host,bytes,dispatcher,event,native,argumentError}) {
    const raw=new WeakMap();
    let idleTimeout=120000,manager;
    const provider=()=>host.licenses;
    function payload(data){
        if(!data?.bytes) throw new argumentError("Missing metadata",2004);
        if(!data.length) throw new argumentError("Empty metadata",3314);
        return data.bytes().slice();
    }
    function run(action,params,timeout) {
        const adapter=provider();
        if (typeof adapter?.[action]!=="function") return Promise.reject(providerError());
        const controller=new AbortController();
        let timer;
        const task=Promise.resolve().then(()=>adapter[action](...params,controller.signal));
        if (!(timeout>0)) return task;
        return Promise.race([task,new Promise((_,reject)=>{
            timer=setTimeout(()=>{controller.abort();reject(new Error("License operation timeout"));},timeout);
        })]).finally(()=>clearTimeout(timer));
    }
    class Events {
        constructor(){Object.assign(this,dispatcher(this));this.bindView(this);}
        send(type,name,...args){this.dispatchEvent(event(type,name,false,false,...args));}
    }
    const DRMDeviceGroup=fields("authenticationMethod domain name serverURL");
    const VoucherAccessInfo=fields("authenticationMethod deviceGroup displayName domain policyID");
    const DRMPlaybackTimeWindow=fields("endDate period startDate");
    class DRMContentData {
        #data;
        constructor(data) {
            const buffer=payload(data);
            raw.set(this,buffer);
            this.#data=provider()?.describe?.(buffer)??{};
        }
        get authenticationMethod(){return this.#data.authenticationMethod??null;}
        get domain(){return this.#data.domain??null;}
        get licenseID(){return this.#data.licenseID??null;}
        get serverURL(){return this.#data.serverURL??null;}
        getVoucherAccessInfo(){
            return (this.#data.access??[]).map(a=>{
                const g=a.deviceGroup;
                return new VoucherAccessInfo(a.authenticationMethod,g?new DRMDeviceGroup(g.authenticationMethod,g.domain,g.name,g.serverURL):null,
                    a.displayName,a.domain,a.policyID);
            });
        }
    }
    class DRMVoucher extends fields("licenseID offlineLeaseEndDate offlineLeaseStartDate playbackTimeWindow policies policyID serverURL voucherEndDate voucherStartDate") {
        constructor(v={}) {
            const w=v.playbackTimeWindow;
            super(v.licenseID,v.offlineLeaseEndDate,v.offlineLeaseStartDate,w?new DRMPlaybackTimeWindow(w.endDate,w.period,w.startDate):null,
                v.policies,v.policyID,v.serverURL,v.voucherEndDate,v.voucherStartDate);
            raw.set(this,v.bytes?.slice());
        }
        toByteArray(){return raw.has(this)&&raw.get(this)?bytes(raw.get(this).slice()):null;}
    }
    class DRMManager extends Events {
        static get isSupported(){return !!provider()?.supported;}
        static get networkIdleTimeout(){return idleTimeout;}
        static set networkIdleTimeout(v){idleTimeout=Math.max(0,v|0);}
        static getDRMManager(){return manager??=new DRMManager();}
        #request(action,args,success,data=null){
            run(action,args,idleTimeout).then(success,error=>this.send("DRMErrorEvent","drmError",
                error.message,error.code??3300,error.subErrorID??0,data));
        }
        authenticate(url,domain,user,password){
            this.#request("authenticate",[url,domain,user,password],token=>this.send("DRMAuthenticationCompleteEvent",
                "authenticationComplete",url,domain,bytes(token)));
        }
        setAuthenticationToken(url,domain,token){this.#request("setAuthenticationToken",[url,domain,payload(token)]);}
        #load(action,data,setting){
            this.#request(action,[raw.get(data),setting],v=>this.send("DRMStatusEvent","drmStatus",data,
                v?new DRMVoucher(v):null,!!v?.isLocal),data);
        }
        loadVoucher(data,setting){this.#load("loadVoucher",data,setting);}
        loadPreviewVoucher(data){this.#load("loadPreviewVoucher",data);}
        resetDRMVouchers(){this.#request("resetDRMVouchers",[]);}
        addToDeviceGroup(group,force=false){this.#request("addToDeviceGroup",[group,force],
            ()=>this.send("DRMDeviceGroupEvent","addToDeviceGroupComplete",group));}
        removeFromDeviceGroup(group){this.#request("removeFromDeviceGroup",[group],
            ()=>this.send("DRMDeviceGroupEvent","removeFromDeviceGroupComplete",group));}
        storeVoucher(voucher){this.#request("storeVoucher",[payload(voucher)]);}
        returnVoucher(url,commit,id,policy){this.#request("returnVoucher",[url,commit,id,policy],
            n=>this.send("DRMReturnVoucherCompleteEvent","returnVoucherComplete",url,id,policy,n));}
    }

    const DRMLicenseDomain=fields("authenticationDomain authenticationMethod name serverUrl");
    const DRMPolicy=fields("authenticationDomain authenticationMethod displayName licenseDomain");
    const LicenseWindow=fields("playbackEndDate playbackPeriodInSeconds playbackStartDate");
    const DRMMetadataInfo=fields("drmMetadata prefetchTimestamp timeRange");
    class DRMMetadata extends fields("licenseID policies serverUrl") {
        constructor(info,buffer){
            const policies=(info.policies??[]).map(p=>{
                const d=p.licenseDomain;
                return new DRMPolicy(p.authenticationDomain,p.authenticationMethod,p.displayName,d?
                    new DRMLicenseDomain(d.authenticationDomain,d.authenticationMethod,d.name,d.serverUrl):null);
            });
            super(info.licenseID,policies,info.serverUrl);raw.set(this,buffer);
        }
    }
    class DRMLicense extends fields("customProperties licenseEndDate licenseID licenseStartDate offlineStorageEndDate offlineStorageStartDate playbackTimeWindow policyID serverUrl") {
        constructor(license) {
            const w=license.playbackTimeWindow;
            super(license.customProperties,license.licenseEndDate,license.licenseID,license.licenseStartDate,
                license.offlineStorageEndDate,license.offlineStorageStartDate,w?
                    new LicenseWindow(w.playbackEndDate,w.playbackPeriodInSeconds,w.playbackStartDate):null,
                license.policyID,license.serverUrl);
            raw.set(this,license.bytes?.slice());
        }
        toBytes(){return raw.get(this)?bytes(raw.get(this).slice()):null;}
    }
    function report(listener,error) {
        if(typeof listener?.onDRMError!=="function") throw error;
        listener.onDRMError(error.code??3300,error.subErrorID??0,error.message,error.serverURL??"");
    }
    class LicenseManager extends PSDKEventDispatcher {
        #timeout=0;
        get maxOperationTime(){return this.#timeout;}
        set maxOperationTime(n){this.#timeout=Math.max(0,n|0);}
        #operation(name,args,listener,method="onDRMOperationComplete",convert) {
            const task=run(name,args,this.#timeout);
            return (convert?task.then(convert):task).then(value=>listener?.[method]?.(value),e=>report(listener,e));
        }
        initialize(listener){return this.#operation("initialize",[],listener);}
        acquireLicense(metadata,setting,listener){
            return this.#operation("acquireLicense",[raw.get(metadata),setting],listener,"onLicenseAcquired",v=>new DRMLicense(v));
        }
        acquirePreviewLicense(metadata,listener){
            return this.#operation("acquirePreviewLicense",[raw.get(metadata)],listener,"onLicenseAcquired",v=>new DRMLicense(v));
        }
        authenticate(metadata,url,domain,user,password,listener){
            return this.#operation("authenticate",[url,domain,user,password,raw.get(metadata)],listener,"onAuthenticationComplete",bytes);
        }
        createMetadataFromBytes(data,listener){
            try {
                const b=payload(data),info=provider()?.describe?.(b);
                if(!info) throw providerError();
                return new DRMMetadata(info,b);
            } catch(error){report(listener,error);return null;}
        }
        metadataInfo(data,time,listener){
            const value=this.createMetadataFromBytes(data,listener);
            return value?new DRMMetadataInfo(value,time,new TimeRange(time,0)):null;
        }
        joinLicenseDomain(domain,force,listener){return this.#operation("joinLicenseDomain",[domain,force],listener);}
        leaveLicenseDomain(domain,listener){return this.#operation("leaveLicenseDomain",[domain],listener);}
        resetDRM(listener){return this.#operation("resetDRM",[],listener);}
        returnLicense(url,id,policy,commit,listener){
            return this.#operation("returnLicense",[url,id,policy,commit],listener,"onLicenseReturnComplete");
        }
        setAuthenticationToken(data,domain,token,listener){
            return this.#operation("setAuthenticationToken",[data.serverUrl,domain,payload(token)],listener);
        }
        storeLicenseBytes(data,listener){return this.#operation("storeLicenseBytes",[payload(data)],listener);}
    }
    class DRMErrorListener {
        constructor(error){this.error=error;}
        onDRMError(...details){return this.error?.(...details);}
    }
    class DRMAcquireLicenseListener extends DRMErrorListener {
        constructor(success,error){super(error);this.success=success;}
        onLicenseAcquired(license){return this.success(license);}
    }
    class DRMAuthenticateListener extends DRMErrorListener {
        constructor(success,error){super(error);this.success=success;}
        onAuthenticationComplete(token){return this.success(token);}
    }
    class DRMReturnLicenseListener extends DRMErrorListener {
        constructor(success,error){super(error);this.success=success;}
        onLicenseReturnComplete(count){return this.success(count);}
    }
    class DRMOperationCompleteListener extends DRMErrorListener {
        constructor(success,error){super(error);this.success=success;}
        onDRMOperationComplete(){return this.success();}
    }
    class TokenDataLoader extends Events {
        #loader; #data=null;
        get tokenData(){return this.#data;}
        load(request){
            this.cancel();this.#data=null;
            const loader=this.#loader=native("URLLoader");
            loader.dataFormat="binary";
            loader.addEventListener("complete",()=>{
                if (loader===this.#loader){this.#data=loader.data;this.send("Event","complete");}
            });
            loader.addEventListener("ioError",e=>{if(loader===this.#loader)this.dispatchEvent(e.clone());});
            loader.load(request);
        }
        cancel(){this.#loader?.close();this.#loader=null;}
    }
    class AuthorizedFeaturesHelper extends Events {
        #loader; #token;
        get authorizedFeatures(){return this.#loader?.authorizedFeatures??null;}
        cancel(){this.#token?.cancel();this.#token=this.#loader=null;}
        close(){this.cancel();}
        loadFrom(url,container="datContainer"){
            this.cancel();
            const token=this.#token=new TokenDataLoader();
            token.addEventListener("complete",()=>this.loadFeatureFromData(token.tokenData,container));
            token.addEventListener("ioError",e=>this.dispatchEvent(e.clone()));
            token.load(native("URLRequest",url));
        }
        loadWithWildcard(url,movie,container="swfContainer"){
            this.loadFrom(String(url).replace("*",encodeURIComponent(movie)),container);
        }
        loadFeatureFromData(data,container="datContainer"){
            this.cancel();
            const loader=this.#loader=native("AuthorizedFeaturesLoader");
            for(const type of ["securityError","complete"])loader.addEventListener(type,e=>{
                if(loader===this.#loader)this.dispatchEvent(e.clone());
            });
            loader.loadAuthorizedFeaturesFromData(data,container);
        }
    }
    return {
        flash:{"flash.net.drm":{DRMContentData,DRMDeviceGroup,DRMManager,DRMPlaybackTimeWindow,DRMVoucher,VoucherAccessInfo}},
        tv:{[core]:{DRMLicenseDomain,DRMLicense,DRMMetadata,DRMManager:LicenseManager,DRMPlaybackTimeWindow:LicenseWindow,
                DRMPolicy,DRMErrorListener,DRMAcquireLicenseListener,DRMAuthenticateListener,DRMOperationCompleteListener,DRMReturnLicenseListener},
            [core+".info"]:{DRMMetadataInfo}, [core+".utils"]:{TokenDataLoader,AuthorizedFeaturesHelper}}
    };
}
)JS";
}
