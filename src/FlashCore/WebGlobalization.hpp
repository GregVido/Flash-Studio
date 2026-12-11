#pragma once

#include <string_view>

namespace flash::web
{
inline constexpr std::string_view globalization_runtime = R"JS(
import { typedVector } from "./as3.js";
import { platformConstants } from "./platform.js";

const status = platformConstants["flash.globalization.LastOperationStatus"];
const digits = new Set(Object.values(platformConstants["flash.globalization.NationalDigitsType"]));
const locales = new Map();
const vector = values => typedVector("String", values, false);

function availableLocales(service) {
    if (!locales.has(service)) {
        const languageCodes = Array.from({length: 26 * 26}, (_, index) =>
            String.fromCharCode(97 + (index / 26 | 0), 97 + index % 26));
        const languages = service.supportedLocalesOf(languageCodes);
        const specific = languages.map(language => new Intl.Locale(language).maximize().baseName);
        locales.set(service, [...new Set([...languages, ...specific, ...service.supportedLocalesOf(navigator.languages ?? [])])].sort());
    }
    return vector(locales.get(service));
}

function localeIdentifier(name) {
    const [identifier, keywords = ""] = String(name).split("@", 2);
    const options = Object.fromEntries(keywords.split(";").filter(value => value.includes("="))
        .map(value => value.split("=", 2)));
    const normalized = identifier.replace(/_/g, "-");
    const locale = new Intl.Locale(normalized.toLowerCase() === "i-default" ?
        (navigator.language || "en-US") : normalized);
    return {locale, options};
}

const states = new WeakMap();
class Localized {
    constructor(name, service) {
        const requested = name == null ? "i-default" : String(name);
        let actual, operation = status.NO_ERROR;
        try {
            const {locale} = localeIdentifier(requested);
            const supported = service.supportedLocalesOf([locale.toString()])[0];
            if (supported) actual = new service(supported).resolvedOptions().locale;
            if (actual && requested !== "i-default" && actual !== locale.toString())
                operation = status.USING_FALLBACK_WARNING;
        } catch { operation = status.ILLEGAL_ARGUMENT_ERROR; }
        if (!actual) {
            actual = new service().resolvedOptions().locale;
            if (operation === status.NO_ERROR) operation = status.USING_DEFAULT_WARNING;
        }
        states.set(this, {requested, actual, operation});
    }
    get requestedLocaleIDName() { return states.get(this).requested; }
    get actualLocaleIDName() { return states.get(this).actual; }
    get lastOperationStatus() { return states.get(this).operation; }
}
const setStatus = (object, operation = status.NO_ERROR) => { states.get(object).operation = operation; };

class LocaleID {
    #value;
    #name;
    #status = status.NO_ERROR;
    constructor(name = "i-default") {
        this.#name = String(name);
        try {
            this.#value = localeIdentifier(this.#name);
            if (this.#name !== "i-default")
                this.#name = this.#value.locale.toString() + (this.#name.includes("@") ? "@" + this.#name.split("@")[1] : "");
        } catch { this.#status = status.ILLEGAL_ARGUMENT_ERROR; }
    }
    get name() { return this.#name; }
    get lastOperationStatus() { return this.#status; }
    getLanguage() { return this.#value?.locale.language ?? ""; }
    getRegion() { return this.#value?.locale.region ?? ""; }
    getScript() { return this.#value?.locale.script ?? ""; }
    getVariant() {
        const locale = this.#value?.locale;
        if (!locale) return "";
        const prefix = [locale.language, locale.script, locale.region].filter(Boolean).join("-");
        return locale.baseName.slice(prefix.length + 1);
    }
    getKeysAndValues() { return {...this.#value?.options}; }
    isRightToLeft() {
        const locale = this.#value?.locale;
        if (!locale) return false;
        const info = locale.getTextInfo?.() ?? locale.textInfo;
        return info ? info.direction === "rtl" :
            /^(Arab|Hebr|Syrc|Thaa|Nkoo|Adlm|Rohg|Samr|Mand)$/.test(locale.maximize().script);
    }
    static determinePreferredLocales(want, have, keyword = "userinterface") {
        const candidates = Array.from(have, name => {
            try { return {name, ...localeIdentifier(name)}; }
            catch { return null; }
        }).filter(Boolean);
        const preferred = new Set();
        for (const name of want) {
            let request;
            try { request = localeIdentifier(name); }
            catch { continue; }
            const base = request.locale;
            const desired = base.maximize();
            let best, score = 0;
            for (const candidate of candidates) {
                if (candidate.locale.language !== base.language) continue;
                const actual = candidate.locale.maximize();
                if (desired.script !== actual.script) continue;
                const ranking = 1 + Number(desired.region === actual.region) +
                    2 * Number(base.baseName === candidate.locale.baseName) +
                    Number(Boolean(request.options[keyword]) && request.options[keyword] === candidate.options[keyword]);
                if (ranking > score) { score = ranking; best = candidate.name; }
            }
            if (best !== undefined) preferred.add(best);
        }
        return vector(preferred);
    }
}

class StringTools extends Localized {
    constructor(name) { super(name, Intl.Collator); }
    static getAvailableLocaleIDNames() { return availableLocales(Intl.Collator); }
    toLowerCase(value) {
        if (value == null) throw new TypeError("Chaîne requise.");
        const result = String(value).toLocaleLowerCase(this.actualLocaleIDName);
        setStatus(this);
        return result;
    }
    toUpperCase(value) {
        if (value == null) throw new TypeError("Chaîne requise.");
        const result = String(value).toLocaleUpperCase(this.actualLocaleIDName);
        setStatus(this);
        return result;
    }
}

class Collator extends Localized {
    #mode;
    #key;
    #collator;
    ignoreCase;
    ignoreDiacritics;
    ignoreCharacterWidth = false;
    ignoreKanaType = false;
    ignoreSymbols = false;
    numericComparison = false;
    constructor(name, mode = "sorting") {
        super(name, Intl.Collator);
        this.#mode = mode === "matching" ? "search" : "sort";
        this.ignoreCase = this.ignoreDiacritics = mode === "matching";
    }
    static getAvailableLocaleIDNames() { return availableLocales(Intl.Collator); }
    compare(first, second) {
        if (first == null || second == null) throw new TypeError("Deux chaînes sont requises.");
        const sensitivity = this.ignoreCase ? this.ignoreDiacritics ? "base" : "accent" :
            this.ignoreDiacritics ? "case" : "variant";
        const key = sensitivity + Boolean(this.ignoreSymbols) + Boolean(this.numericComparison);
        if (this.#key !== key) {
            this.#collator = new Intl.Collator(this.actualLocaleIDName, {
                usage: this.#mode, sensitivity, ignorePunctuation: Boolean(this.ignoreSymbols), numeric: Boolean(this.numericComparison),
            });
            this.#key = key;
        }
        const prepare = value => {
            let text = String(value);
            if (this.ignoreCharacterWidth) text = text.replace(/[\u3000\uff01-\uffee]+/g, part => part.normalize("NFKC"));
            if (this.ignoreKanaType) text = text.replace(/[\u30a1-\u30f6]/g, char => String.fromCharCode(char.charCodeAt(0) - 0x60));
            if (this.ignoreSymbols) text = text.replace(/[\p{P}\p{S}]/gu, "");
            return text;
        };
        setStatus(this);
        return Math.sign(this.#collator.compare(prepare(first), prepare(second)));
    }
    equals(first, second) { return this.compare(first, second) === 0; }
}

class NumberParseResult {
    #value; #start; #end;
    constructor(value = NaN, startIndex = 0x7fffffff, endIndex = 0x7fffffff) {
        this.#value = Number(value);
        this.#start = startIndex | 0;
        this.#end = endIndex | 0;
    }
    get value() { return this.#value; }
    get startIndex() { return this.#start; }
    get endIndex() { return this.#end; }
}

const negativeNumber = ["(n)", "-n", "- n", "n-", "n -"];
const quote = value => String(value).replace(/[.*+?^\$\{\}()|[\]\\]/g, "\\$&");
const part = (parts, type, fallback) => parts.find(item => item.type === type)?.value ?? fallback;
const symbolic = parts => parts.map(item => {
    if (item.type === "integer") return "n";
    if (item.type === "minusSign") return "-";
    if (item.type === "currency") return "¤";
    if (item.type === "literal") return item.value.replace(/[\u061c\u200e\u200f]/g, "").replace(/\s/g, " ");
    return "";
}).join("");
const patternIndex = (patterns, template, fallback) => {
    const index = patterns.indexOf(template);
    return index < 0 ? fallback : index;
};

class DecimalFormat extends Localized {
    #formatter;
    #fractionKey = "";
    #groups;
    #pattern = "";
    #digitsType;
    decimalSeparator;
    groupingSeparator;
    negativeSymbol;
    fractionalDigits;
    leadingZero = true;
    trailingZeros = false;
    useGrouping = true;
    constructor(name, currency) {
        super(name, Intl.NumberFormat);
        const number = new Intl.NumberFormat(this.actualLocaleIDName, currency ? {style:"currency", currency} : {});
        const parts = number.formatToParts(-123456789012.5);
        this.decimalSeparator = part(parts, "decimal", ".");
        this.groupingSeparator = part(parts, "group", ",");
        this.negativeSymbol = part(parts, "minusSign", "-");
        this.fractionalDigits = number.resolvedOptions().maximumFractionDigits;
        this.#digitsType = part(new Intl.NumberFormat(this.actualLocaleIDName).formatToParts(0), "integer", "0").codePointAt(0);
        const sizes = parts.filter(item => item.type === "integer").map(item => [...item.value].length).slice(1).reverse();
        const operation = this.lastOperationStatus;
        this.groupingPattern = sizes.length > 1 && sizes[0] !== sizes[1] ? sizes[0] + ";" + sizes[1] + ";*" : (sizes[0] ?? 3) + ";*";
        setStatus(this, operation);
    }
    static getAvailableLocaleIDNames() { return availableLocales(Intl.NumberFormat); }
    get digitsType() { return this.#digitsType; }
    set digitsType(value) {
        if (!digits.has(value >>> 0)) { setStatus(this, status.INVALID_ATTR_VALUE); return; }
        this.#digitsType = value >>> 0;
        setStatus(this);
    }
    get groupingPattern() { return this.#pattern; }
    set groupingPattern(value) {
        if (value == null) throw new TypeError("Motif de groupement requis.");
        if (!/^[1-9](?:;[1-9])*(?:;\*)?$/.test(value)) { setStatus(this, status.INVALID_ATTR_VALUE); return; }
        this.#pattern = String(value);
        this.#groups = this.#pattern.split(";");
        setStatus(this);
    }
    formatMagnitude(value) {
        const precision = Math.max(0, Math.min(20, this.fractionalDigits | 0));
        const trailing = this.trailingZeros ? precision : 0;
        const key = precision + ":" + trailing;
        if (this.#fractionKey !== key) {
            this.#formatter = new Intl.NumberFormat("en-US", {useGrouping:false, maximumFractionDigits:precision, minimumFractionDigits:trailing});
            this.#fractionKey = key;
        }
        const [whole, fraction] = this.#formatter.format(Math.abs(value)).split(".");
        const localize = value => value.replace(/\d/g, digit => String.fromCodePoint(this.#digitsType + Number(digit)));
        let integerPart = localize(whole);
        if (this.useGrouping && /^\d+$/.test(whole)) {
            let remaining = whole, group = 0;
            const chunks = [];
            while (remaining.length) {
                const next = this.#groups[group];
                if (next === undefined) break;
                const size = next === "*" ? this.#groups[group - 1] : next;
                if (remaining.length <= Number(size)) break;
                chunks.unshift(remaining.slice(-Number(size)));
                remaining = remaining.slice(0, -Number(size));
                if (next !== "*") group++;
            }
            integerPart = [remaining, ...chunks].map(localize).join(this.groupingSeparator);
        }
        return (fraction && !this.leadingZero && whole === "0" ? "" : integerPart) +
            (fraction === undefined ? "" : this.decimalSeparator + localize(fraction));
    }
    parseMagnitude(input, positive, negative, currency = false) {
        if (input == null) throw new TypeError("Texte à analyser requis.");
        const source = String(input);
        const numbers = "0-9" + String.fromCodePoint(this.#digitsType) + "-" + String.fromCodePoint(this.#digitsType + 9);
        const digit = "[" + numbers + "]";
        const group = this.groupingSeparator ? "(?:" + quote(this.groupingSeparator) + digit + "+)*" : "";
        const decimal = this.decimalSeparator ? quote(this.decimalSeparator) : null;
        const fraction = decimal ? "(?:" + decimal + digit + "+)?" : "";
        const magnitude = "(" + digit + "+" + group + fraction + (decimal ? "|" + decimal + digit + "+" : "") + ")";
        const compile = pattern => [...pattern].map(token => token === "n" ? magnitude :
            token === "-" ? quote(this.negativeSymbol) + "\\s?" :
            token === "¤" ? "([^\\p{N}\\s()]+)?" : token === " " ? "\\s*" : quote(token)).join("");
        const matches = [];
        for (const [pattern, sign] of [[negative, -1], [positive, 1]]) {
            const match = new RegExp((currency ? "^\\s*" : "") + compile(pattern) + (currency ? "\\s*$" : ""), "u").exec(source);
            if (match) matches.push({match, sign, currencyFirst: pattern.indexOf("¤") < pattern.indexOf("n")});
        }
        const found = matches.sort((a, b) => a.match.index - b.match.index || b.match[0].length - a.match[0].length)[0];
        if (!found) { setStatus(this, status.PARSE_ERROR); return null; }
        const {match, sign, currencyFirst} = found;
        let native = match[currency && currencyFirst ? 2 : 1];
        if (this.groupingSeparator) native = native.split(this.groupingSeparator).join("");
        if (this.decimalSeparator) native = native.replace(this.decimalSeparator, ".");
        native = [...native].map(character => {
            const ordinal = character.codePointAt(0) - this.#digitsType;
            return ordinal >= 0 && ordinal <= 9 ? String(ordinal) : character;
        }).join("");
        const value = Number(native) * sign;
        setStatus(this, Number.isFinite(value) ? status.NO_ERROR : status.NUMBER_OVERFLOW_ERROR);
        return {value, start:match.index, end:match.index + match[0].length, currency:currency ? match[currencyFirst ? 1 : 2] ?? "" : null};
    }
}

class NumberFormatter extends DecimalFormat {
    negativeNumberFormat;
    constructor(name) {
        super(name);
        this.negativeNumberFormat = patternIndex(negativeNumber, symbolic(
            new Intl.NumberFormat(this.actualLocaleIDName, {useGrouping:false}).formatToParts(-123)), 1);
    }
    formatNumber(value) { return this.#format(Number(value)); }
    formatInt(value) { return this.#format(value | 0); }
    formatUint(value) { return this.#format(value >>> 0); }
    #format(value) {
        const number = this.formatMagnitude(value);
        setStatus(this);
        return value < 0 ? (negativeNumber[this.negativeNumberFormat] ?? "-n").replace(/[-n]/g, token =>
            token === "-" ? this.negativeSymbol : number) : number;
    }
    parse(text) {
        const found = this.parseMagnitude(text, "n", negativeNumber[this.negativeNumberFormat] ?? "-n");
        return found ? new NumberParseResult(found.value, found.start, found.end) : new NumberParseResult();
    }
    parseNumber(text) { return this.parse(text).value; }
}

)JS" R"JS(
const positiveCurrency = ["¤n", "n¤", "¤ n", "n ¤"];
const negativeCurrency = ["(¤n)", "-¤n", "¤-n", "¤n-", "(n¤)", "-n¤", "n-¤", "n¤-",
    "-n ¤", "-¤ n", "n ¤-", "¤ n-", "¤ -n", "n- ¤", "(¤ n)", "(n ¤)"];
// Default currencies for locale regions. setCurrency can override the default per formatter.
const regionCurrencies = Object.fromEntries((
    "AD:EUR AE:AED AF:AFN AG:XCD AI:XCD AL:ALL AM:AMD AO:AOA AR:ARS AS:USD AT:EUR AU:AUD AW:AWG AX:EUR AZ:AZN " +
    "BA:BAM BB:BBD BD:BDT BE:EUR BF:XOF BG:EUR BH:BHD BI:BIF BJ:XOF BL:EUR BM:BMD BN:BND BO:BOB BQ:USD BR:BRL BS:BSD BT:BTN BW:BWP BY:BYN BZ:BZD " +
    "CA:CAD CC:AUD CD:CDF CF:XAF CG:XAF CH:CHF CI:XOF CK:NZD CL:CLP CM:XAF CN:CNY CO:COP CR:CRC CU:CUP CV:CVE CW:XCG CX:AUD CY:EUR CZ:CZK " +
    "DE:EUR DJ:DJF DK:DKK DM:XCD DO:DOP DZ:DZD EC:USD EE:EUR EG:EGP ER:ERN ES:EUR ET:ETB FI:EUR FJ:FJD FK:FKP FM:USD FO:DKK FR:EUR " +
    "GA:XAF GB:GBP GD:XCD GE:GEL GF:EUR GG:GBP GH:GHS GI:GIP GL:DKK GM:GMD GN:GNF GP:EUR GQ:XAF GR:EUR GT:GTQ GU:USD GW:XOF GY:GYD " +
    "HK:HKD HN:HNL HR:EUR HT:HTG HU:HUF ID:IDR IE:EUR IL:ILS IM:GBP IN:INR IO:USD IQ:IQD IR:IRR IS:ISK IT:EUR " +
    "JE:GBP JM:JMD JO:JOD JP:JPY KE:KES KG:KGS KH:KHR KI:AUD KM:KMF KN:XCD KP:KPW KR:KRW KW:KWD KY:KYD KZ:KZT " +
    "LA:LAK LB:LBP LC:XCD LI:CHF LK:LKR LR:LRD LS:LSL LT:EUR LU:EUR LV:EUR LY:LYD MA:MAD MC:EUR MD:MDL ME:EUR MF:EUR MG:MGA " +
    "MH:USD MK:MKD ML:XOF MM:MMK MN:MNT MO:MOP MP:USD MQ:EUR MR:MRU MS:XCD MT:EUR MU:MUR MV:MVR MW:MWK MX:MXN MY:MYR MZ:MZN " +
    "NA:NAD NC:XPF NE:XOF NF:AUD NG:NGN NI:NIO NL:EUR NO:NOK NP:NPR NR:AUD NU:NZD NZ:NZD OM:OMR " +
    "PA:PAB PE:PEN PF:XPF PG:PGK PH:PHP PK:PKR PL:PLN PM:EUR PN:NZD PR:USD PS:ILS PT:EUR PW:USD PY:PYG QA:QAR " +
    "RE:EUR RO:RON RS:RSD RU:RUB RW:RWF SA:SAR SB:SBD SC:SCR SD:SDG SE:SEK SG:SGD SH:SHP SI:EUR SJ:NOK SK:EUR SL:SLE SM:EUR SN:XOF SO:SOS SR:SRD SS:SSP ST:STN SV:USD SX:XCG SY:SYP SZ:SZL " +
    "TC:USD TD:XAF TG:XOF TH:THB TJ:TJS TK:NZD TL:USD TM:TMT TN:TND TO:TOP TR:TRY TT:TTD TV:AUD TW:TWD TZ:TZS " +
    "UA:UAH UG:UGX UM:USD US:USD UY:UYU UZ:UZS VA:EUR VC:XCD VE:VES VG:USD VI:USD VN:VND VU:VUV WF:XPF WS:WST XK:EUR YE:YER YT:EUR ZA:ZAR ZM:ZMW ZW:ZWG"
).split(" ").map(pair => pair.split(":")));

class CurrencyParseResult {
    #value; #currency;
    constructor(value = NaN, currency = null) {
        this.#value = Number(value);
        this.#currency = currency == null ? null : String(currency);
    }
    get value() { return this.#value; }
    get currencyString() { return this.#currency; }
}

class CurrencyFormatter extends DecimalFormat {
    #code;
    #symbol;
    positiveCurrencyFormat;
    negativeCurrencyFormat;
    constructor(name) {
        let currency;
        try { currency = regionCurrencies[localeIdentifier(name ?? "i-default").locale.maximize().region]; }
        catch {}
        currency ??= "XXX";
        super(name, currency);
        this.#code = currency;
        this.trailingZeros = true;
        const formatter = new Intl.NumberFormat(this.actualLocaleIDName, {style:"currency", currency, useGrouping:false});
        this.#symbol = part(formatter.formatToParts(0), "currency", currency);
        this.positiveCurrencyFormat = patternIndex(positiveCurrency, symbolic(formatter.formatToParts(123)), 0);
        this.negativeCurrencyFormat = patternIndex(negativeCurrency, symbolic(formatter.formatToParts(-123)), 1);
    }
    get currencyISOCode() { return this.#code; }
    get currencySymbol() { return this.#symbol; }
    setCurrency(code, symbol) {
        if (code == null || symbol == null) throw new TypeError("Code et symbole de devise requis.");
        const normalized = String(code).toUpperCase();
        if (!/^[A-Z]{3}$/.test(normalized)) { setStatus(this, status.ILLEGAL_ARGUMENT_ERROR); return; }
        this.#code = normalized;
        this.#symbol = String(symbol);
        setStatus(this);
    }
    formattingWithCurrencySymbolIsSafe(code) {
        if (code == null) throw new TypeError("Code de devise requis.");
        setStatus(this);
        return String(code).toUpperCase() === this.#code;
    }
    format(value, withCurrencySymbol = false) {
        const number = this.formatMagnitude(Number(value));
        const symbol = withCurrencySymbol ? this.#symbol : this.#code;
        const pattern = value < 0 ? negativeCurrency[this.negativeCurrencyFormat] ?? "-¤n" :
            positiveCurrency[this.positiveCurrencyFormat] ?? "¤n";
        setStatus(this);
        return pattern.replace(/[¤n-]/g, token => token === "¤" ? symbol : token === "n" ? number : this.negativeSymbol);
    }
    parse(text) {
        const found = this.parseMagnitude(text, positiveCurrency[this.positiveCurrencyFormat] ?? "¤n",
            negativeCurrency[this.negativeCurrencyFormat] ?? "-¤n", true);
        return found ? new CurrencyParseResult(found.value, found.currency) : new CurrencyParseResult();
    }
}

const dateStyles = new Set(["long", "medium", "short", "none"]);
const dateTokens = /'(?:[^']|'')*'|y{1,4}|M{1,5}|L{1,5}|d{1,2}|E{1,6}|H{1,2}|h{1,2}|m{1,2}|s{1,2}|S{1,3}|a|G{1,5}|z{1,4}|[^A-Za-z']+|./g;
const textWidth = length => length === 5 || length === 6 ? "narrow" : length >= 4 ? "long" : "short";

class DateTimeFormatter extends Localized {
    #dateStyle;
    #timeStyle;
    #pattern = "";
    #tokens;
    #formats = new Map();
    constructor(name, dateStyle = "long", timeStyle = "long") {
        super(name, Intl.DateTimeFormat);
        const operation = this.lastOperationStatus;
        this.setDateTimeStyles(dateStyle, timeStyle);
        if (this.lastOperationStatus === status.NO_ERROR) setStatus(this, operation);
    }
    static getAvailableLocaleIDNames() { return availableLocales(Intl.DateTimeFormat); }
    getDateStyle() { return this.#dateStyle; }
    getTimeStyle() { return this.#timeStyle; }
    setDateTimeStyles(dateStyle, timeStyle) {
        if (!dateStyles.has(dateStyle) || !dateStyles.has(timeStyle)) {
            setStatus(this, status.INVALID_ATTR_VALUE);
            return;
        }
        this.#dateStyle = dateStyle;
        this.#timeStyle = timeStyle;
        this.#tokens = null;
        this.#formats.clear();
        setStatus(this);
    }
    setDateTimePattern(pattern) {
        if (pattern == null) throw new TypeError("Motif de date requis.");
        const text = String(pattern), tokens = text.match(dateTokens) ?? [];
        if (tokens.some(token => /^[A-Za-z']/.test(token) &&
            (token === "'" || !/^(?:'|[yMLdEHhmsSaGz])/.test(token)))) {
            setStatus(this, status.PATTERN_SYNTAX_ERROR);
            return;
        }
        this.#pattern = text;
        this.#tokens = tokens;
        this.#dateStyle = this.#timeStyle = "custom";
        this.#formats.clear();
        setStatus(this);
    }
    getDateTimePattern() {
        if (this.#tokens) return this.#pattern;
        if (this.#dateStyle === "none" && this.#timeStyle === "none") return "";
        const format = this.#styleFormat(true);
        const parts = format.formatToParts(new Date(Date.UTC(2009, 10, 5, 16, 5, 9)));
        const hour = format.resolvedOptions().hour12 ? "h" : "H";
        const short = this.#dateStyle === "short";
        return parts.map(item => ({
            year: item.value.length === 2 ? "yy" : "yyyy", month: short ? "M" : this.#dateStyle === "long" ? "MMMM" : "MMM",
            day: "d", hour, minute: "mm", second: "ss", weekday: "EEEE", dayPeriod: "a", timeZoneName: "z", era: "G",
            literal: /[A-Za-z']/.test(item.value) ? "'" + item.value.replace(/'/g, "''") + "'" : item.value,
        })[item.type] ?? item.value).join("");
    }
    #intl(options, utc) {
        const key = JSON.stringify(options) + utc;
        if (!this.#formats.has(key))
            this.#formats.set(key, new Intl.DateTimeFormat(this.actualLocaleIDName, utc ? {...options, timeZone:"UTC"} : options));
        return this.#formats.get(key);
    }
    #styleFormat(utc) {
        const options = {};
        if (this.#dateStyle !== "none") options.dateStyle = this.#dateStyle;
        if (this.#timeStyle !== "none") options.timeStyle = this.#timeStyle;
        return this.#intl(options, utc);
    }
    format(date) { return this.#format(date, false); }
    formatUTC(date) { return this.#format(date, true); }
    #format(date, utc) {
        if (!(date instanceof Date) || !Number.isFinite(date.valueOf())) {
            setStatus(this, status.ILLEGAL_ARGUMENT_ERROR);
            return "";
        }
        setStatus(this);
        if (this.#tokens) return this.#tokens.map(token => this.#field(date, token, utc)).join("");
        return this.#dateStyle === "none" && this.#timeStyle === "none" ? "" : this.#styleFormat(utc).format(date);
    }
    #field(date, token, utc) {
        const key = token[0], size = token.length, width = size === 2 ? "2-digit" : "numeric";
        if (key === "'") return token === "''" ? "'" : token.slice(1, -1).replace(/''/g, "'");
        const field = ({y:"year", M:"month", L:"month", d:"day", E:"weekday", h:"hour", H:"hour",
            m:"minute", s:"second", S:"fractionalSecond", a:"dayPeriod", G:"era", z:"timeZoneName"})[key];
        if (!field) return token;
        let options = {[field]:width};
        if (field === "month" && size >= 3 || field === "weekday" || field === "era") options[field] = textWidth(size);
        if (field === "year") options.year = size === 2 ? "2-digit" : "numeric";
        if (field === "hour" || field === "dayPeriod") options = {hour:width, hourCycle:key === "H" ? "h23" : "h12"};
        if (field === "fractionalSecond") options = {second:"numeric", fractionalSecondDigits:size};
        if (field === "timeZoneName") options = {hour:"numeric", timeZoneName:size < 4 ? "short" : "long"};
        const value = part(this.#intl(options, utc).formatToParts(date), field, "");
        return size === 2 && ["month", "day", "hour", "minute", "second"].includes(field) && value.length === 1 ?
            new Intl.NumberFormat(this.actualLocaleIDName).format(0) + value : value;
    }
    getFirstWeekday() {
        const locale = new Intl.Locale(this.actualLocaleIDName);
        const info = locale.getWeekInfo?.() ?? locale.weekInfo;
        setStatus(this);
        return (info?.firstDay ?? 1) % 7;
    }
    getMonthNames(style = "full", context = "standalone") { return this.#names("month", 12, style, context); }
    getWeekdayNames(style = "full", context = "standalone") { return this.#names("weekday", 7, style, context); }
    #names(field, count, style, context) {
        const width = ({"full":"long", "longAbbreviation":"short", "shortAbbreviation":"narrow"})[style];
        if (!width || !["format", "standalone"].includes(context)) {
            setStatus(this, status.INVALID_ATTR_VALUE);
            return vector([]);
        }
        const options = {[field]:width};
        if (field === "month" && context === "format") options.day = "numeric";
        const formatter = this.#intl(options, true);
        const values = Array.from({length:count}, (_, index) => {
            const date = field === "month" ? Date.UTC(2024, index, 15) : Date.UTC(2024, 0, index + 7);
            return part(formatter.formatToParts(date), field, "");
        });
        setStatus(this);
        return vector(values);
    }
}

export const globalizationClasses = {LocaleID, StringTools, Collator, NumberFormatter, NumberParseResult,
    CurrencyFormatter, CurrencyParseResult, DateTimeFormatter};
const globalizationPrototypes = new Map(Object.entries(globalizationClasses).map(([name, type]) => [type.prototype, name]));
export const globalizationName = value => value !== null && typeof value === "object" ?
    globalizationPrototypes.get(Object.getPrototypeOf(value)) : undefined;
)JS";
}
