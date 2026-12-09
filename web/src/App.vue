<template>
  <div class="mx-auto max-w-5xl px-3 py-4 sm:px-4 sm:py-5">
    <!-- Header -->
    <header class="mb-5 flex flex-wrap items-center justify-between gap-4 border-b border-slate-800 pb-4">
      <div>
        <h1 class="text-lg font-bold tracking-tight text-slate-100">ESP32 OpenSVR</h1>
        <p class="font-mono text-xs text-slate-400">
          {{ status ? `v${status.fw_version} · ${status.wifi.hostname}.local (${status.wifi.ip})` : 'Loading status...' }}
        </p>
      </div>

      <div class="flex flex-wrap gap-2" role="region" aria-label="System status">
        <span class="inline-flex items-center gap-2 rounded-full border border-slate-800 bg-slate-900 px-2.5 py-1 text-[11px] text-slate-200 sm:px-3 sm:text-xs">
          <span aria-hidden="true" class="h-2 w-2 rounded-full" :class="wifiDotClass" />
          <span>{{ wifiPillText }}</span>
        </span>
        <span class="inline-flex items-center gap-2 rounded-full border border-slate-800 bg-slate-900 px-2.5 py-1 text-[11px] text-slate-200 sm:px-3 sm:text-xs">
          <span aria-hidden="true" class="h-2 w-2 rounded-full" :class="dosDotClass" />
          <span>{{ dosPillText }}</span>
        </span>
        <span class="inline-flex items-center gap-2 rounded-full border border-slate-800 bg-slate-900 px-2.5 py-1 text-[11px] text-slate-200 sm:px-3 sm:text-xs">
          <span aria-hidden="true" class="h-2 w-2 rounded-full" :class="sdDotClass" />
          <span>{{ sdPillText }}</span>
        </span>
      </div>
    </header>

    <main>
    <!-- Headless UI TabGroup -->
    <TabGroup :selectedIndex="selectedTab" @change="selectedTab = $event">
      <TabList class="mb-4 flex gap-1.5 overflow-x-auto pb-1">
        <Tab v-for="t in tabs" :key="t.label" v-slot="{ selected }" as="template">
          <button
            type="button"
            :class="[
              'inline-flex items-center gap-2 whitespace-nowrap rounded-lg border px-3.5 py-2 text-sm font-semibold transition focus:outline-none',
              selected
                ? 'border-amber-500 bg-amber-500 text-slate-950'
                : 'border-slate-800 bg-slate-900 text-slate-400 hover:text-slate-200',
            ]"
          >
            <component :is="t.icon" aria-hidden="true" class="h-4 w-4" />
            <span>{{ t.label }}</span>
          </button>
        </Tab>
      </TabList>

      <TabPanels>
        <TabPanel>
          <FileManagerTab :status="status" @toast="showToast" @refresh="refreshStatus" />
        </TabPanel>
        <TabPanel>
          <OpenlnkTab
            :status="status"
            :settings="settings"
            @toast="showToast"
            @refresh="refreshStatus"
            @reload-settings="loadSettings"
          />
        </TabPanel>
        <TabPanel :unmount="false">
          <TerminalTab :status="status" @toast="showToast" @refresh="refreshStatus" />
        </TabPanel>
        <TabPanel>
          <WifiTab :status="status" :settings="settings" @toast="showToast" />
        </TabPanel>
        <TabPanel>
          <OtaTab
            :status="status"
            :settings="settings"
            @toast="showToast"
            @refresh="refreshStatus"
            @reload-settings="loadSettings"
          />
        </TabPanel>
      </TabPanels>
    </TabGroup>
    </main>

    <!-- Toast -->
    <div
      v-if="toastMsg"
      role="status"
      aria-live="polite"
      class="fixed inset-x-3 bottom-3 z-50 flex items-center justify-between gap-3 rounded-xl border border-amber-500/60 bg-slate-900 px-4 py-2.5 text-sm text-slate-100 shadow-2xl sm:inset-x-auto sm:right-4 sm:bottom-4 sm:max-w-sm"
    >
      <span>{{ toastMsg }}</span>
      <button
        type="button"
        aria-label="Dismiss notification"
        class="rounded p-0.5 text-slate-400 hover:bg-slate-800 hover:text-slate-100"
        @click="toastMsg = ''"
      >
        <XMarkIcon aria-hidden="true" class="h-4 w-4" />
      </button>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref } from 'vue';
import { Tab, TabGroup, TabList, TabPanel, TabPanels } from '@headlessui/vue';
import {
  ArrowPathRoundedSquareIcon,
  CommandLineIcon,
  ComputerDesktopIcon,
  FolderIcon,
  WifiIcon,
  XMarkIcon,
} from '@heroicons/vue/20/solid';
import FileManagerTab from './components/FileManagerTab.vue';
import OpenlnkTab from './components/OpenlnkTab.vue';
import TerminalTab from './components/TerminalTab.vue';
import WifiTab from './components/WifiTab.vue';
import OtaTab from './components/OtaTab.vue';
import { apiJson, type AppSettings, type SystemStatus } from './api';

const tabs = [
  { label: 'File Manager', icon: FolderIcon },
  { label: 'OpenLNK & Drive', icon: CommandLineIcon },
  { label: 'Remote Terminal', icon: ComputerDesktopIcon },
  { label: 'Wi-Fi', icon: WifiIcon },
  { label: 'Firmware & OTA', icon: ArrowPathRoundedSquareIcon },
];
const selectedTab = ref(0);
const initialTabPicked = ref(false);

const status = ref<SystemStatus | null>(null);
const settings = ref<AppSettings | null>(null);

const toastMsg = ref('');
let toastTimer: number | undefined;
let pollTimer: number | undefined;

function showToast(msg: string) {
  toastMsg.value = msg;
  clearTimeout(toastTimer);
  toastTimer = window.setTimeout(() => {
    toastMsg.value = '';
  }, 3500);
}

const wifiDotClass = computed(() => {
  const m = status.value?.wifi.mode;
  if (m === 'sta') return 'bg-emerald-400 shadow-[0_0_8px_#34d399]';
  if (m === 'ap') return 'bg-amber-400';
  return 'bg-rose-500';
});

const wifiPillText = computed(() => {
  const w = status.value?.wifi;
  if (!w) return 'Wi-Fi';
  if (w.mode === 'sta') return `${w.ssid} (${w.rssi} dBm)`;
  if (w.mode === 'ap') return `AP: ${w.ssid}`;
  return 'Offline';
});

const dosDotClass = computed(() => {
  const o = status.value?.opensvr;
  if (o?.terminal_mode) return 'bg-sky-400 shadow-[0_0_8px_#38bdf8]';
  const ls = o?.link_state ?? 0;
  if (ls === 2) return 'bg-emerald-400 shadow-[0_0_8px_#34d399]';
  if (ls === 1) return 'bg-amber-400';
  return 'bg-slate-500';
});

const dosPillText = computed(() => {
  const o = status.value?.opensvr;
  if (!o) return 'DOS Link';
  if (o.terminal_mode) return `Terminal @ ${o.current_baud} bps`;
  if (o.link_state === 2) return `DOS @ ${o.current_baud} bps`;
  return o.link_state === 1 ? 'Syncing...' : 'Waiting for DOS';
});

const sdDotClass = computed(() => {
  const h = status.value?.sd.health;
  if (h === 'ready') return 'bg-emerald-400 shadow-[0_0_8px_#34d399]';
  if (h === 'not_fat16') return 'bg-amber-400';
  return 'bg-rose-500';
});

const sdPillText = computed(() => {
  const s = status.value?.sd;
  if (!s) return 'Storage';
  if (s.health === 'ready') {
    return s.backend === 'flash'
      ? `${s.drive_letter}: Flash (${s.filesystem || 'FAT12'})`
      : `${s.drive_letter}: ${s.filesystem || 'FAT16'}`;
  }
  return s.health === 'not_fat16' ? 'Not FAT16' : 'No Storage';
});

async function refreshStatus() {
  try {
    const st = await apiJson<SystemStatus>('/api/status');
    status.value = st;
    if (!initialTabPicked.value) {
      initialTabPicked.value = true;
      if (st.wifi.mode === 'ap') {
        const wifiIdx = tabs.findIndex((t) => t.label === 'Wi-Fi');
        if (wifiIdx >= 0) selectedTab.value = wifiIdx;
      }
    }
  } catch {
    // ignore transient poll error
  }
}

async function loadSettings() {
  try {
    settings.value = await apiJson<AppSettings>('/api/settings');
  } catch (e) {
    showToast(`Failed to load settings: ${(e as Error).message}`);
  }
}

onMounted(() => {
  loadSettings();
  refreshStatus();
  pollTimer = window.setInterval(refreshStatus, 4000);
});

onUnmounted(() => {
  clearInterval(pollTimer);
  clearTimeout(toastTimer);
});
</script>
