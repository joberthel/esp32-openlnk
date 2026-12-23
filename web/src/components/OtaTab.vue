<template>
  <div class="flex flex-col gap-8">
    <BaseCard title="Firmware">
      <div class="rows">
        <StatRow label="Installed" :value="status?.fw_version || '-'" />
        <StatRow label="Latest on GitHub" :value="latestVersionDisplay" />
        <StatRow label="Running for" :value="status ? formatUptime(status.uptime_ms) : '-'" />
        <StatRow label="Free memory" :value="status ? formatBytes(status.heap_free) : '-'" />
      </div>

      <div class="fld">
        <label :for="repoId">GitHub repository (owner/repo)</label>
        <input
          :id="repoId"
          v-model="form.github_repo"
          type="text"
          maxlength="64"
          placeholder="joberthel/esp32-openlnk"
          class="inp"
        />
      </div>

      <ToggleSwitch
        v-model="form.auto_update"
        label="Update automatically"
        description="Checks 15s after boot and every 6 hours. Turns off when you install a local firmware file."
      />

      <AlertBanner v-if="checkMsg" :tone="checkTone" :label="checkLabel">
        {{ checkMsg }}
      </AlertBanner>

      <div class="btn-row">
        <BaseButton variant="primary" :loading="saving" loading-label="Saving..." @click="saveOtaSettings">
          Save settings
        </BaseButton>
        <BaseButton :loading="checking" loading-label="Checking..." @click="checkGithub">Check GitHub</BaseButton>
        <BaseButton v-if="updateAvailable && latestAssetUrl" variant="success" @click="installConfirmOpen = true">
          Install GitHub Release
        </BaseButton>
      </div>
    </BaseCard>

    <BaseCard title="Install from file">
      <FileDropzone
        cta="Drop firmware.bin here"
        hint="This turns automatic updates off. The ESP32 reboots after flashing."
        accept=".bin"
        aria-label="Upload firmware binary"
        :progress="{ active: flashing, label: 'Flashing firmware...', pct: flashPct }"
        @select="onSelectBin"
      />

      <div class="btn-row">
        <BaseButton variant="danger" @click="rebootConfirmOpen = true">Reboot ESP32</BaseButton>
      </div>
    </BaseCard>

    <ConfirmDialog
      :open="installConfirmOpen"
      title="Install GitHub Release"
      message="Download and flash the latest GitHub release now? The ESP32 will reboot afterwards."
      confirm-label="Install & Reboot"
      @confirm="installGithub"
      @cancel="installConfirmOpen = false"
    />

    <ConfirmDialog
      :open="manualConfirmOpen"
      title="Flash Local Firmware"
      :message="pendingFile ? `Flash '${pendingFile.name}' (${formatBytes(pendingFile.size)})?\nGitHub Auto-Update will be automatically disabled.` : ''"
      confirm-label="Flash Firmware"
      :danger="true"
      @confirm="runManualUpload"
      @cancel="manualConfirmOpen = false"
    />

    <ConfirmDialog
      :open="rebootConfirmOpen"
      title="Reboot ESP32"
      message="Reboot ESP32 OpenLNK now?"
      confirm-label="Reboot"
      :danger="true"
      @confirm="rebootDevice"
      @cancel="rebootConfirmOpen = false"
    />
  </div>
</template>

<script setup lang="ts">
import { computed, reactive, ref, useId, watch } from 'vue';
import AlertBanner from './ui/AlertBanner.vue';
import BaseButton from './ui/BaseButton.vue';
import BaseCard from './ui/BaseCard.vue';
import FileDropzone from './ui/FileDropzone.vue';
import StatRow from './ui/StatRow.vue';
import ToggleSwitch from './ui/ToggleSwitch.vue';
import ConfirmDialog from './ConfirmDialog.vue';
import {
  apiJson,
  formatBytes,
  formatUptime,
  uploadWithProgress,
  type AppSettings,
  type OtaCheckResult,
  type SystemStatus,
} from '../api';

const props = defineProps<{
  status: SystemStatus | null;
  settings: AppSettings | null;
}>();

const emit = defineEmits<{
  toast: [msg: string];
  refresh: [];
  reloadSettings: [];
}>();

const repoId = useId();

const form = reactive({
  auto_update: false,
  github_repo: 'joberthel/esp32-openlnk',
});

const checkMsg = ref('');
const checkTone = ref<'ok' | 'warn' | 'err'>('ok');
const checkLabel = ref('OK');
const updateAvailable = ref(false);
const latestAssetUrl = ref('');
const latestVersion = ref('');
const saving = ref(false);
const checking = ref(false);

const flashing = ref(false);
const flashPct = ref(0);
const pendingFile = ref<File | null>(null);

const installConfirmOpen = ref(false);
const manualConfirmOpen = ref(false);
const rebootConfirmOpen = ref(false);

watch(
  () => props.settings,
  (s) => {
    if (!s) return;
    form.auto_update = s.auto_update;
    form.github_repo = s.github_repo || 'joberthel/esp32-openlnk';
  },
  { immediate: true },
);

const latestVersionDisplay = computed(() => {
  if (latestVersion.value) return latestVersion.value;
  if (props.status?.ota.checked) {
    return props.status.ota.latest_version || 'Error';
  }
  return '-';
});

async function saveOtaSettings() {
  if (saving.value) return;
  saving.value = true;
  try {
    await apiJson('/api/settings', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(form),
    });
    emit('toast', 'Update settings saved');
    emit('refresh');
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  } finally {
    saving.value = false;
  }
}

async function checkGithub() {
  if (checking.value) return;
  checking.value = true;
  checkMsg.value = 'Checking GitHub Releases...';
  checkTone.value = 'warn';
  checkLabel.value = 'WORKING';
  try {
    const r = await apiJson<OtaCheckResult>('/api/ota/check');
    latestVersion.value = r.latest_version || '';
    latestAssetUrl.value = r.asset_url || '';
    updateAvailable.value = !!r.update_available;
    if (!r.ok) {
      checkTone.value = 'err';
      checkLabel.value = 'ERROR';
      checkMsg.value = r.error || 'Check failed';
    } else if (r.update_available) {
      checkTone.value = 'warn';
      checkLabel.value = 'UPDATE';
      checkMsg.value = `New release available: ${r.latest_version} (${formatBytes(r.asset_size)})`;
    } else {
      checkTone.value = 'ok';
      checkLabel.value = 'OK';
      checkMsg.value = `Firmware is up to date (${r.current_version})`;
    }
  } catch (e) {
    checkTone.value = 'err';
    checkLabel.value = 'ERROR';
    checkMsg.value = `Error: ${(e as Error).message}`;
  } finally {
    checking.value = false;
  }
}

async function installGithub() {
  installConfirmOpen.value = false;
  if (!latestAssetUrl.value) return;
  try {
    await apiJson('/api/ota/github', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ url: latestAssetUrl.value }),
    });
    emit('toast', 'GitHub update started! Please wait ~20 seconds...');
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  }
}

function onSelectBin(files: FileList) {
  if (files.length) {
    pendingFile.value = files[0];
    manualConfirmOpen.value = true;
  }
}

async function runManualUpload() {
  manualConfirmOpen.value = false;
  const f = pendingFile.value;
  if (!f) return;
  flashing.value = true;
  flashPct.value = 0;
  try {
    await uploadWithProgress('/api/ota/upload', 'firmware', f, (pct) => {
      flashPct.value = pct;
    });
    emit('toast', 'Firmware flashed! Rebooting ESP32...');
    form.auto_update = false;
    emit('reloadSettings');
    setTimeout(() => location.reload(), 6000);
  } catch (e) {
    flashing.value = false;
    emit('toast', `OTA error: ${(e as Error).message}`);
  }
}

async function rebootDevice() {
  rebootConfirmOpen.value = false;
  try {
    await apiJson('/api/reboot', { method: 'POST' });
    emit('toast', 'Rebooting...');
    setTimeout(() => location.reload(), 5000);
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  }
}
</script>
