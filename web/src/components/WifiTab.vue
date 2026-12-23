<template>
  <BaseCard title="Wi-Fi">
    <AlertBanner v-if="status?.wifi.mode === 'sta'" tone="ok">
      Connected to <strong>{{ status.wifi.ssid }}</strong> ({{ status.wifi.rssi }} dBm).
      IP: <strong>{{ status.wifi.ip }}</strong>. mDNS:
      <strong>http://{{ status.wifi.hostname }}.local</strong>
    </AlertBanner>
    <AlertBanner v-else tone="warn" label="SETUP AP">
      <strong>{{ status?.wifi.ssid || 'ESP32 OpenLNK' }}</strong> is active (IP
      <strong>{{ status?.wifi.ip || '192.168.4.1' }}</strong>). Configure your home Wi-Fi below.
    </AlertBanner>

    <div class="fields">
      <div class="fld">
        <label :for="ids.ssid">Network name (SSID)</label>
        <input
          :id="ids.ssid"
          v-model="form.wifi_ssid"
          type="text"
          maxlength="32"
          placeholder="HomeNetwork"
          autocomplete="off"
          class="inp"
        />
      </div>

      <div class="fld">
        <label :for="ids.pass">Password</label>
        <div class="flex gap-2">
          <input
            :id="ids.pass"
            v-model="form.wifi_pass"
            :type="showPass ? 'text' : 'password'"
            maxlength="64"
            :placeholder="settings?.wifi_pass_set ? '(saved - leave blank to keep)' : 'Wi-Fi password'"
            autocomplete="off"
            class="inp"
          />
          <button
            type="button"
            :aria-pressed="showPass"
            :aria-label="showPass ? 'Hide Wi-Fi password' : 'Show Wi-Fi password'"
            class="btn"
            @click="showPass = !showPass"
          >
            {{ showPass ? 'Hide' : 'Show' }}
          </button>
        </div>
        <span class="fld-hint">Leave blank to keep the saved one</span>
      </div>

      <div class="fld">
        <label :for="ids.host">Device name (mDNS)</label>
        <input :id="ids.host" v-model="form.hostname" type="text" maxlength="32" placeholder="openlnk" class="inp" />
        <span class="fld-hint">Opens at http://{{ form.hostname || 'openlnk' }}.local</span>
      </div>
    </div>

    <div class="btn-row">
      <BaseButton variant="primary" :loading="saving" loading-label="Saving..." @click="saveWifi">
        Save &amp; Connect
      </BaseButton>
      <BaseButton :loading="scanning" loading-label="Scanning..." @click="scan">Scan Networks</BaseButton>
      <BaseButton variant="danger" @click="clearConfirmOpen = true">Clear Wi-Fi (AP Mode)</BaseButton>
    </div>

    <div v-if="networks.length" class="flex flex-col bg-blue p-2 text-cyan" role="group" aria-label="Found networks">
      <button v-for="n in networks" :key="n.ssid" type="button" class="net" @click="form.wifi_ssid = n.ssid">
        <span>{{ n.ssid }}</span>
        <span>{{ n.rssi }} dBm, {{ n.enc ? 'locked' : 'open' }}</span>
      </button>
    </div>

    <p class="copy">
      No Wi-Fi? OpenLNK opens its own setup network. You can also hold the BOOT button (GPIO 9) for 5 seconds to reset
      Wi-Fi.
    </p>

    <ConfirmDialog
      :open="clearConfirmOpen"
      title="Clear Wi-Fi Credentials"
      message="Clear saved Wi-Fi credentials and switch to the open 'ESP32 OpenLNK' AP?"
      confirm-label="Clear & Switch"
      :danger="true"
      @confirm="clearWifi"
      @cancel="clearConfirmOpen = false"
    />
  </BaseCard>
</template>

<script setup lang="ts">
import { reactive, ref, useId, watch } from 'vue';
import AlertBanner from './ui/AlertBanner.vue';
import BaseButton from './ui/BaseButton.vue';
import BaseCard from './ui/BaseCard.vue';
import ConfirmDialog from './ConfirmDialog.vue';
import { apiJson, type AppSettings, type SystemStatus, type WifiNetwork } from '../api';

const props = defineProps<{
  status: SystemStatus | null;
  settings: AppSettings | null;
}>();

const emit = defineEmits<{
  toast: [msg: string];
}>();

const uid = useId();
const ids = { ssid: `${uid}-ssid`, pass: `${uid}-pass`, host: `${uid}-host` };

const form = reactive({
  wifi_ssid: '',
  wifi_pass: '',
  hostname: 'openlnk',
});

const networks = ref<WifiNetwork[]>([]);
const scanning = ref(false);
const saving = ref(false);
const showPass = ref(false);
const clearConfirmOpen = ref(false);

watch(
  () => props.settings,
  (s) => {
    if (!s) return;
    form.wifi_ssid = s.wifi_ssid || '';
    form.wifi_pass = '';
    form.hostname = s.hostname || 'openlnk';
  },
  { immediate: true },
);

async function saveWifi() {
  if (saving.value) return;
  saving.value = true;
  const payload: Record<string, string> = {
    wifi_ssid: form.wifi_ssid.trim(),
    hostname: form.hostname.trim(),
  };
  if (form.wifi_pass.length > 0 || payload.wifi_ssid.length === 0) {
    payload.wifi_pass = form.wifi_pass;
  }
  try {
    await apiJson('/api/settings', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload),
    });
    emit('toast', 'Wi-Fi saved - reconnecting...');
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  } finally {
    saving.value = false;
  }
}

async function clearWifi() {
  clearConfirmOpen.value = false;
  try {
    await apiJson('/api/settings', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ wifi_ssid: '', wifi_pass: '' }),
    });
    emit('toast', 'Wi-Fi cleared - starting setup AP...');
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  }
}

async function scan() {
  if (scanning.value) return;
  scanning.value = true;
  try {
    const res = await apiJson<{ networks: WifiNetwork[] }>('/api/wifi/scan');
    networks.value = res.networks || [];
    if (networks.value.length === 0) {
      emit('toast', 'No networks found');
    }
  } catch (e) {
    emit('toast', `Scan failed: ${(e as Error).message}`);
  } finally {
    scanning.value = false;
  }
}
</script>
