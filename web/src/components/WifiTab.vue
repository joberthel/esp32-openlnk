<template>
  <BaseCard title="Wi-Fi Configuration">
    <AlertBanner v-if="status?.wifi.mode === 'sta'" tone="ok" class="mb-4">
      Connected to <strong>{{ status.wifi.ssid }}</strong> · IP:
      <strong class="font-mono">{{ status.wifi.ip }}</strong> · mDNS:
      <strong class="font-mono">http://{{ status.wifi.hostname }}.local</strong>
    </AlertBanner>
    <AlertBanner v-else tone="warn" class="mb-4">
      Setup AP active: <strong>{{ status?.wifi.ssid || 'ESP32 OpenLNK' }}</strong> (IP
      <strong class="font-mono">{{ status?.wifi.ip || '192.168.4.1' }}</strong>). Configure your home Wi-Fi below.
    </AlertBanner>

    <div class="grid gap-4 sm:grid-cols-2">
      <label class="block text-xs font-medium text-slate-400">
        Wi-Fi SSID
        <input
          v-model="form.wifi_ssid"
          type="text"
          maxlength="32"
          placeholder="HomeNetwork"
          class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 text-sm text-slate-100 focus:border-amber-500 focus:outline-none"
        />
      </label>

      <label class="block text-xs font-medium text-slate-400">
        Wi-Fi Password (leave blank to keep current)
        <div class="relative mt-1.5">
          <input
            v-model="form.wifi_pass"
            :type="showPass ? 'text' : 'password'"
            maxlength="64"
            :placeholder="settings?.wifi_pass_set ? '(saved — leave blank to keep)' : 'Wi-Fi password'"
            class="w-full rounded-lg border border-slate-700 bg-slate-950 py-2 pr-14 pl-3 text-sm text-slate-100 focus:border-amber-500 focus:outline-none"
          />
          <button
            type="button"
            :aria-pressed="showPass"
            :aria-label="showPass ? 'Hide Wi-Fi password' : 'Show Wi-Fi password'"
            class="absolute top-1/2 right-2 -translate-y-1/2 rounded p-1 text-slate-400 hover:bg-slate-800 hover:text-slate-200"
            @click="showPass = !showPass"
          >
            <EyeSlashIcon v-if="showPass" aria-hidden="true" class="h-4 w-4" />
            <EyeIcon v-else aria-hidden="true" class="h-4 w-4" />
          </button>
        </div>
      </label>

      <label class="block text-xs font-medium text-slate-400">
        mDNS Hostname (.local)
        <input
          v-model="form.hostname"
          type="text"
          maxlength="32"
          placeholder="openlnk"
          class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 font-mono text-sm text-slate-100 focus:border-amber-500 focus:outline-none"
        />
      </label>
    </div>

    <div class="mt-4 flex flex-wrap gap-2">
      <BaseButton variant="primary" :loading="saving" loading-label="Saving..." @click="saveWifi">
        Save &amp; Connect
      </BaseButton>
      <BaseButton :loading="scanning" loading-label="Scanning..." @click="scan">
        Scan Networks
      </BaseButton>
      <BaseButton variant="danger" @click="clearConfirmOpen = true">
        Clear Wi-Fi (AP Mode)
      </BaseButton>
    </div>

    <div v-if="networks.length" class="mt-4 flex flex-wrap gap-2">
      <button
        v-for="n in networks"
        :key="n.ssid"
        type="button"
        class="inline-flex items-center gap-1.5 rounded-lg border border-slate-700 bg-slate-800 px-3 py-1.5 text-xs text-slate-200 transition hover:border-amber-500"
        @click="form.wifi_ssid = n.ssid"
      >
        <LockClosedIcon v-if="n.enc" aria-hidden="true" class="h-3.5 w-3.5 text-slate-400" />
        <span>{{ n.ssid }} ({{ n.rssi }} dBm)</span>
      </button>
    </div>

    <p class="mt-4 text-xs text-slate-400">
      Tip: If no Wi-Fi is configured or unreachable, the open setup AP starts automatically. You can also hold the
      onboard <strong>BOOT button (GPIO 9)</strong> for 5 seconds to reset Wi-Fi.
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
import { reactive, ref, watch } from 'vue';
import { EyeIcon, EyeSlashIcon, LockClosedIcon } from '@heroicons/vue/20/solid';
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
    emit('toast', 'Wi-Fi saved — reconnecting...');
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
    emit('toast', 'Wi-Fi cleared — starting setup AP...');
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
