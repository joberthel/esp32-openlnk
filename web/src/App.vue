<template>
  <div class="flex min-h-screen flex-col">
    <!-- Masthead -->
    <header class="bg-black px-4 py-6 sm:px-6">
      <div class="mx-auto flex max-w-[976px] flex-wrap items-center gap-x-16 gap-y-6">
        <div class="flex flex-col gap-2 text-grey">
          <h1 class="mark">
            OpenLNK
          </h1>
          <span>Serial drive server for MS-DOS</span>
          <span v-if="status">Version {{ status.fw_version }}</span>
          <span v-else>Loading status...</span>
          <span v-if="status">{{ status.wifi.hostname }}.local ({{ status.wifi.ip }})</span>
        </div>

        <!-- Wi-Fi router = drive = MS-DOS PC, joined by cables that show the real state -->
        <div role="group" aria-label="Connection status" class="flex min-w-0 flex-[1_1_320px] items-start">
          <button type="button" class="node" :aria-label="wifiNode.label" @click="selectedTab = TAB_WIFI">
            <PixelIcon name="wifi" />
            <span class="node-a text-white">{{ wifiNode.a }}</span>
            <span class="node-b text-grey">{{ wifiNode.b }}</span>
          </button>
          <span aria-hidden="true" class="cable" :class="`cable-${wifiNode.cable}`" />
          <button type="button" class="node" :aria-label="driveNode.label" @click="selectedTab = TAB_FILES">
            <PixelIcon name="card" />
            <span class="node-a text-white">{{ driveNode.a }}</span>
            <span class="node-b text-grey">{{ driveNode.b }}</span>
          </button>
          <span aria-hidden="true" class="cable" :class="`cable-${dosNode.cable}`" />
          <button type="button" class="node" :aria-label="dosNode.label" @click="selectedTab = TAB_DRIVE">
            <PixelIcon name="pc" />
            <span class="node-a text-white">{{ dosNode.a }}</span>
            <span class="node-b text-grey">{{ dosNode.b }}</span>
          </button>
        </div>
      </div>
    </header>

    <!-- Headless UI TabGroup -->
    <TabGroup :selectedIndex="selectedTab" as="div" class="flex flex-1 flex-col" @change="selectedTab = $event">
      <div class="bg-grey px-2 sm:px-4">
        <TabList aria-label="Sections" class="mx-auto flex max-w-[992px] flex-wrap">
          <Tab v-for="t in tabs" :key="t" v-slot="{ selected }" as="template">
            <button
              type="button"
              class="min-h-11 px-2 sm:h-10 sm:min-h-0 sm:px-4"
              :class="selected ? 'bg-black text-white' : 'bg-transparent text-black hover:bg-black hover:text-yellow'"
            >
              {{ t }}
            </button>
          </Tab>
        </TabList>
      </div>

      <main class="flex-1 px-4 py-8 sm:px-6">
        <div class="mx-auto flex max-w-[976px] flex-col gap-8">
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

          <footer class="flex flex-wrap items-center justify-between gap-4">
            <a href="https://github.com/joberthel/esp32-openlnk" class="badge">
              <span>Made for</span>
              <span class="text-yellow">MS-DOS 5.0 - 6.22</span>
            </a>
            <span class="copy bg-black p-2 text-grey">
              Font:
              <a href="https://int10h.org/oldschool-pc-fonts/" class="text-cyan underline hover:bg-cyan hover:text-black">
                IBM VGA by VileR</a
              >, CC BY-SA 4.0
            </span>
          </footer>
        </div>
      </main>
    </TabGroup>

    <!-- Toast -->
    <div
      v-if="toastMsg"
      role="status"
      aria-live="polite"
      class="fixed inset-x-0 bottom-0 z-50 flex min-h-11 items-center justify-between gap-4 bg-cyan px-4 text-black sm:px-6"
    >
      <span>{{ toastMsg }}</span>
      <button type="button" class="act" @click="toastMsg = ''">Close</button>
    </div>
  </div>
</template>

<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref } from 'vue';
import { Tab, TabGroup, TabList, TabPanel, TabPanels } from '@headlessui/vue';
import FileManagerTab from './components/FileManagerTab.vue';
import OpenlnkTab from './components/OpenlnkTab.vue';
import TerminalTab from './components/TerminalTab.vue';
import WifiTab from './components/WifiTab.vue';
import OtaTab from './components/OtaTab.vue';
import PixelIcon from './components/ui/PixelIcon.vue';
import { apiJson, type AppSettings, type SystemStatus } from './api';

const tabs = ['Files', 'Drive', 'Terminal', 'Wi-Fi', 'Firmware'];
const TAB_FILES = 0;
const TAB_DRIVE = 1;
const TAB_WIFI = tabs.indexOf('Wi-Fi');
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

type CableState = 'up' | 'sync' | 'down';

interface StatusNode {
  a: string;
  b: string;
  cable: CableState;
  label: string;
}

// Wi-Fi router node. The cable to the right is the Wi-Fi link.
const wifiNode = computed<StatusNode>(() => {
  const w = status.value?.wifi;
  let a = 'Wi-Fi';
  let b = 'Loading...';
  let cable: CableState = 'down';
  if (w?.mode === 'sta') {
    a = w.ssid;
    b = `${w.rssi} dBm`;
    cable = 'up';
  } else if (w?.mode === 'ap') {
    a = 'AP mode';
    b = w.ssid;
    cable = 'sync';
  } else if (w) {
    a = 'Offline';
    b = 'No Wi-Fi';
  }
  return { a, b, cable, label: `Wi-Fi: ${a}, ${b}. Open Wi-Fi settings` };
});

// Drive node, shows the storage health in text.
const driveNode = computed<StatusNode>(() => {
  const s = status.value?.sd;
  let b = 'Loading...';
  if (s) {
    if (s.health === 'ready') b = s.backend === 'flash' ? `Flash ${s.filesystem || 'FAT12'}` : s.filesystem || 'FAT16';
    else b = s.health === 'not_fat16' ? 'Not FAT16' : 'No storage';
  }
  const a = `Drive ${s?.drive_letter || 'C'}:`;
  return { a, b, cable: 'down', label: `${a} ${b}. Open files` };
});

// MS-DOS PC node. The cable to its left is the serial link.
const dosNode = computed<StatusNode>(() => {
  const o = status.value?.openlnk;
  let b = 'Loading...';
  let cable: CableState = 'down';
  if (o) {
    if (o.paused) {
      b = 'Paused';
    } else if (o.terminal_mode) {
      b = `Terminal ${o.current_baud} bps`;
      cable = 'up';
    } else if (o.link_state === 2) {
      b = `${o.current_baud} bps`;
      cable = 'up';
    } else if (o.link_state === 1) {
      b = 'Syncing...';
      cable = 'sync';
    } else {
      b = 'Waiting for DOS';
    }
  }
  return { a: 'MS-DOS PC', b, cable, label: `MS-DOS PC: ${b}. Open drive settings` };
});

async function refreshStatus() {
  try {
    const st = await apiJson<SystemStatus>('/api/status');
    status.value = st;
    if (!initialTabPicked.value) {
      initialTabPicked.value = true;
      if (st.wifi.mode === 'ap') {
        if (TAB_WIFI >= 0) selectedTab.value = TAB_WIFI;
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
