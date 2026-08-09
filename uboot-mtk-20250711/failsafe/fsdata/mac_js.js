const FACTORY_MAC_ITEMS = [
    { name: "eth0", label: "2.5G Ethernet 1", offset: "0x24" },
    { name: "eth1", label: "2.5G Ethernet 2", offset: "0x2a" },
    { name: "wifi0", label: "Wi-Fi 1", offset: "0x04" },
    { name: "wifi1", label: "Wi-Fi 2", offset: "0x0a" },
];

function macSetStatus(message) {
    const status = document.getElementById("mac_status");
    if (status) status.textContent = message || "";
}

function macNormalize(input) {
    if (!input) return null;
    const m = String(input).trim().toLowerCase().match(/^([0-9a-f]{2}):([0-9a-f]{2}):([0-9a-f]{2}):([0-9a-f]{2}):([0-9a-f]{2}):([0-9a-f]{2})$/);
    if (!m) return null;
    const bytes = m.slice(1).map(x => parseInt(x, 16));
    const allZero = bytes.every(x => x === 0);
    const allFf = bytes.every(x => x === 255);
    if (allZero || allFf || (bytes[0] & 1)) return null;
    return bytes.map(x => x.toString(16).padStart(2, "0")).join(":");
}

function macAdd(base, add) {
    const bytes = base.split(":").map(x => parseInt(x, 16));
    let nic = ((bytes[3] << 16) | (bytes[4] << 8) | bytes[5]) + add;
    nic &= 0xffffff;
    bytes[0] = (bytes[0] | 0x02) & 0xfe;
    bytes[3] = (nic >> 16) & 0xff;
    bytes[4] = (nic >> 8) & 0xff;
    bytes[5] = nic & 0xff;
    return bytes.map(x => x.toString(16).padStart(2, "0")).join(":");
}

function macRandomValue() {
    const bytes = new Uint8Array(6);
    if (window.crypto && window.crypto.getRandomValues) {
        window.crypto.getRandomValues(bytes);
    } else {
        for (let i = 0; i < bytes.length; i++) bytes[i] = Math.floor(Math.random() * 256);
    }
    bytes[0] = (bytes[0] | 0x02) & 0xfe;
    if (!bytes[3] && !bytes[4] && !bytes[5]) bytes[5] = 1;
    return bytes.map(x => x.toString(16).padStart(2, "0")).join(":");
}

function macCollect() {
    const values = {};
    const seen = {};
    for (const item of FACTORY_MAC_ITEMS) {
        const input = document.getElementById("mac_" + item.name);
        const mac = macNormalize(input ? input.value : "");
        if (!mac) return { error: "invalid_mac" };
        if (seen[mac]) return { error: "duplicate_mac" };
        seen[mac] = true;
        values[item.name] = mac;
    }
    return { values: values };
}

function macRender(items) {
    const table = document.getElementById("mac_table");
    if (!table) return;
    const byName = {};
    (items || []).forEach(item => { byName[item.name] = item; });
    FACTORY_MAC_ITEMS.forEach(function (item) {
        const input = document.getElementById("mac_" + item.name);
        if (input && byName[item.name] && byName[item.name].mac) input.value = byName[item.name].mac;
    });
}

async function macRead() {
    try {
        macSetStatus(t("mac.status.reading"));
        const formData = new FormData();
        formData.append("op", "read");
        const response = await fetch("/factory-mac/read", { method: "POST", body: formData });
        const responseText = await response.text();
        let payload;
        try { payload = JSON.parse(responseText); } catch (error) { macSetStatus(t("flash.status.error") + " parse"); return; }
        if (!response.ok || !payload || !payload.ok) {
            macSetStatus(t("flash.status.error") + " " + (payload && payload.error ? payload.error : response.status));
            return;
        }
        macRender(payload.items || []);
        macSetStatus(payload.generated ? t("mac.status.generated") : t("flash.status.done"));
    } catch (error) {
        macSetStatus(t("flash.status.error") + " " + (error && error.message ? error.message : String(error)));
    }
}

function macRandom() {
    const base = macRandomValue();
    FACTORY_MAC_ITEMS.forEach(function (item, idx) {
        const input = document.getElementById("mac_" + item.name);
        if (input) input.value = macAdd(base, idx);
    });
    macSetStatus(t("mac.status.random"));
}

function macRandomOne(name) {
    const input = document.getElementById("mac_" + name);
    if (input) input.value = macRandomValue();
    macSetStatus(t("mac.status.random"));
}

async function macSave() {
    const collected = macCollect();
    if (collected.error) {
        macSetStatus(t("mac.error." + collected.error, collected.error));
        return;
    }
    if (!await appConfirm(t("mac.confirm.save"))) return;
    try {
        macSetStatus(t("flash.status.writing"));
        const formData = new FormData();
        formData.append("op", "write");
        FACTORY_MAC_ITEMS.forEach(item => formData.append(item.name, collected.values[item.name]));
        const response = await fetch("/factory-mac/write", { method: "POST", body: formData });
        const responseText = await response.text();
        let payload;
        try { payload = JSON.parse(responseText); } catch (error) { macSetStatus(t("flash.status.error") + " parse"); return; }
        if (!response.ok || !payload || !payload.ok) {
            macSetStatus(t("flash.status.error") + " " + (payload && payload.error ? payload.error : response.status));
            return;
        }
        macRender(payload.items || []);
        macSetStatus(t("mac.status.saved"));
    } catch (error) {
        macSetStatus(t("flash.status.error") + " " + (error && error.message ? error.message : String(error)));
    }
}

function macInit() {
    macRender([]);
    macRead();
}
