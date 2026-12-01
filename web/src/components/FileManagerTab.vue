<template>
  <div class="space-y-4">
    <!-- Storage Status Banner -->
    <AlertBanner v-if="status?.sd.health === 'no_card'" tone="err">
      No SD card or internal flash available. Insert a microSD card and click Remount.
      <template #action>
        <BaseButton size="sm" :loading="remounting" loading-label="Checking..." @click="remountSd">
          Remount
        </BaseButton>
      </template>
    </AlertBanner>

    <AlertBanner v-else-if="status?.sd.health === 'not_fat16'" tone="warn">
      SD card detected ({{ formatBytes(status.sd.card_bytes) }}), but
      <strong>not MS-DOS FAT16 (&le; 2 GB)</strong>.
      <template #action>
        <BaseButton variant="primary" size="sm" @click="askFormat">
          Format as FAT16 (2 GB)
        </BaseButton>
      </template>
    </AlertBanner>

    <AlertBanner v-else-if="status?.sd.backend === 'flash'" tone="ok">
      No SD card detected — using <strong>Internal ESP32 Flash (~832 KB FAT12)</strong> as fallback drive.
      <template #action>
        <BaseButton size="sm" :loading="remounting" loading-label="Checking..." @click="remountSd">
          Check SD
        </BaseButton>
      </template>
    </AlertBanner>

    <!-- Main File Manager Card -->
    <BaseCard>
      <template #title>
        <h2 class="text-base font-semibold text-slate-100">
          {{ status?.sd.backend === 'flash' ? 'Internal Flash' : 'SD Card' }}
        </h2>
        <span class="rounded-md bg-slate-800 px-2 py-0.5 font-mono text-xs font-semibold text-amber-400">
          {{ status?.sd.drive_letter || 'C' }}:{{ status?.sd.label ? ` ${status.sd.label}` : '' }}
        </span>
      </template>
      <template #actions>
        <BaseButton size="sm" :loading="remounting" loading-label="Checking..." @click="remountSd">
          <ArrowPathIcon aria-hidden="true" class="h-3.5 w-3.5" />
          <span>Remount</span>
        </BaseButton>
        <BaseButton size="sm" @click="openMkdirModal">
          <FolderPlusIcon aria-hidden="true" class="h-3.5 w-3.5" />
          <span>Folder</span>
        </BaseButton>
      </template>

      <FileDropzone
        cta="Drop files here"
        hint="Filenames are automatically normalized to MS-DOS 8.3 format. Multi-file upload supported."
        aria-label="Upload files to active drive"
        :multiple="true"
        :progress="{ active: uploading, label: uploadLabel, pct: uploadPct }"
        @select="uploadFiles"
      />

      <!-- Breadcrumbs + Free Space -->
      <div class="my-3 flex flex-wrap items-center justify-between gap-2">
        <BreadcrumbNav
          :root-label="`${status?.sd.drive_letter || 'C'}:`"
          :path="curPath"
          @navigate="openDir"
        />

        <div v-if="status && status.sd.total_bytes > 0" class="flex items-center gap-2.5">
          <div
            role="progressbar"
            :aria-valuenow="usedPct"
            aria-valuemin="0"
            aria-valuemax="100"
            :aria-label="`Storage used: ${usedPct}%`"
            class="h-1.5 w-24 overflow-hidden rounded-full border border-slate-800 bg-slate-950"
          >
            <div
              class="h-full transition-all"
              :class="usedPct > 95 ? 'bg-rose-500' : usedPct > 80 ? 'bg-amber-500' : 'bg-emerald-500'"
              :style="{ width: `${usedPct}%` }"
            />
          </div>
          <span class="font-mono text-xs text-slate-400">
            Free: {{ formatBytes(status.sd.free_bytes) }} / {{ formatBytes(status.sd.total_bytes) }}
          </span>
        </div>
      </div>

      <!-- File Table with @dnd-kit/vue Drag & Drop Move -->
      <DragDropProvider @dragEnd="onDragEnd">
        <div class="overflow-x-auto">
          <table class="w-full border-collapse text-left text-sm">
            <caption class="sr-only">Files and folders in {{ curPath }}</caption>
            <thead>
              <tr class="border-b border-slate-800 text-xs uppercase text-slate-400">
                <th scope="col" class="px-2.5 py-2 font-semibold">Name</th>
                <th scope="col" class="w-28 px-2.5 py-2 font-semibold">Size</th>
                <th scope="col" class="w-40 px-2.5 py-2 text-right font-semibold">Actions</th>
              </tr>
            </thead>
            <tbody>
              <ParentDirRow
                v-if="curPath !== '/'"
                :parent-path="parentPath"
                @navigate="openDir"
              />
              <tr v-if="loadingFiles">
                <td colspan="3" class="px-2.5 py-6 text-center text-sm text-slate-400">Loading...</td>
              </tr>
              <tr v-else-if="filesError">
                <td colspan="3" class="px-2.5 py-6 text-center text-sm text-rose-400">{{ filesError }}</td>
              </tr>
              <tr v-else-if="sortedEntries.length === 0">
                <td colspan="3" class="px-2.5 py-6 text-center text-sm text-slate-400">Directory is empty</td>
              </tr>
              <FileRow
                v-for="item in sortedEntries"
                v-else
                :key="item.name"
                :item="item"
                :full-path="joinPath(item.name)"
                @open-dir="openDir"
                @delete="askDelete"
              />
            </tbody>
          </table>
        </div>

        <DragOverlay>
          <template #default="{ source }">
            <div
              v-if="source"
              class="rounded-lg border border-amber-400 bg-slate-900 px-3 py-1.5 font-mono text-xs font-semibold text-amber-300 shadow-xl"
            >
              {{ (source.data as { name?: string }).name || 'Moving...' }}
            </div>
          </template>
        </DragOverlay>
      </DragDropProvider>
    </BaseCard>

    <!-- New Folder Modal -->
    <TransitionRoot :show="mkdirOpen" as="template">
      <Dialog @close="mkdirOpen = false" class="relative z-50">
        <TransitionChild
          as="template"
          enter="duration-150 ease-out"
          enter-from="opacity-0"
          enter-to="opacity-100"
          leave="duration-100 ease-in"
          leave-from="opacity-100"
          leave-to="opacity-0"
        >
          <div class="fixed inset-0 bg-black/70 backdrop-blur-xs" aria-hidden="true" />
        </TransitionChild>
        <div class="fixed inset-0 flex items-center justify-center p-4">
          <TransitionChild
            as="template"
            enter="duration-150 ease-out"
            enter-from="opacity-0 scale-95"
            enter-to="opacity-100 scale-100"
            leave="duration-100 ease-in"
            leave-from="opacity-100 scale-100"
            leave-to="opacity-0 scale-95"
          >
            <DialogPanel class="w-full max-w-sm rounded-xl border border-slate-700 bg-slate-900 p-5 shadow-2xl">
              <DialogTitle class="text-base font-semibold text-slate-100">Create New Folder</DialogTitle>
              <DialogDescription class="mt-1 text-xs text-slate-400">
                Name will be normalized to MS-DOS 8.3 format.
              </DialogDescription>
              <label for="new-folder-name" class="mt-3 block text-xs font-medium text-slate-400">
                Folder name
                <input
                  id="new-folder-name"
                  ref="folderInput"
                  v-model="newFolderName"
                  type="text"
                  maxlength="12"
                  placeholder="GAMES"
                  class="mt-1.5 w-full rounded-lg border border-slate-700 bg-slate-950 px-3 py-2 font-mono text-sm text-slate-100 uppercase focus:border-amber-500 focus:outline-none"
                  @keyup.enter="confirmMkdir"
                />
              </label>
              <div class="mt-4 flex justify-end gap-2">
                <BaseButton size="sm" @click="mkdirOpen = false">Cancel</BaseButton>
                <BaseButton variant="primary" size="sm" :disabled="!newFolderName.trim()" @click="confirmMkdir">
                  Create
                </BaseButton>
              </div>
            </DialogPanel>
          </TransitionChild>
        </div>
      </Dialog>
    </TransitionRoot>

    <ConfirmDialog
      :open="confirmState.open"
      :title="confirmState.title"
      :message="confirmState.message"
      :confirm-label="confirmState.confirmLabel"
      :danger="true"
      @confirm="runConfirmAction"
      @cancel="confirmState.open = false"
    />
  </div>
</template>

<script setup lang="ts">
import { computed, nextTick, onMounted, ref } from 'vue';
import { Dialog, DialogDescription, DialogPanel, DialogTitle, TransitionChild, TransitionRoot } from '@headlessui/vue';
import { DragDropProvider, DragOverlay } from '@dnd-kit/vue';
import { ArrowPathIcon, FolderPlusIcon } from '@heroicons/vue/20/solid';
import AlertBanner from './ui/AlertBanner.vue';
import BaseButton from './ui/BaseButton.vue';
import BaseCard from './ui/BaseCard.vue';
import BreadcrumbNav from './ui/BreadcrumbNav.vue';
import FileDropzone from './ui/FileDropzone.vue';
import FileRow from './FileRow.vue';
import ParentDirRow from './ParentDirRow.vue';
import ConfirmDialog from './ConfirmDialog.vue';
import { apiJson, formatBytes, uploadWithProgress, type FileEntry, type SystemStatus } from '../api';

const props = defineProps<{
  status: SystemStatus | null;
}>();

const emit = defineEmits<{
  toast: [msg: string];
  refresh: [];
}>();

const curPath = ref('/');
const entries = ref<FileEntry[]>([]);
const loadingFiles = ref(false);
const filesError = ref('');

const folderInput = ref<HTMLInputElement | null>(null);
const remounting = ref(false);
const uploading = ref(false);
const uploadLabel = ref('');
const uploadPct = ref(0);

const mkdirOpen = ref(false);
const newFolderName = ref('');

const confirmState = ref<{
  open: boolean;
  title: string;
  message: string;
  confirmLabel: string;
  action: (() => Promise<void>) | null;
}>({
  open: false,
  title: '',
  message: '',
  confirmLabel: 'Confirm',
  action: null,
});

const usedPct = computed(() => {
  const s = props.status?.sd;
  if (!s || !s.total_bytes) return 0;
  const used = Math.max(0, s.total_bytes - s.free_bytes);
  return Math.min(100, Math.round((used * 100) / s.total_bytes));
});

const parentPath = computed(() => {
  const idx = curPath.value.lastIndexOf('/');
  return idx > 0 ? curPath.value.slice(0, idx) : '/';
});

const sortedEntries = computed(() => {
  return [...entries.value].sort((a, b) => {
    if (a.is_dir !== b.is_dir) return a.is_dir ? -1 : 1;
    return a.name.localeCompare(b.name);
  });
});

function joinPath(name: string): string {
  return curPath.value === '/' ? `/${name}` : `${curPath.value}/${name}`;
}

async function loadFiles() {
  loadingFiles.value = true;
  filesError.value = '';
  try {
    const res = await apiJson<{ entries: FileEntry[] }>(`/api/files?path=${encodeURIComponent(curPath.value)}`);
    entries.value = res.entries || [];
  } catch (e) {
    filesError.value = (e as Error).message;
    entries.value = [];
  } finally {
    loadingFiles.value = false;
  }
}

function openDir(path: string) {
  curPath.value = path || '/';
  loadFiles();
}

async function remountSd() {
  if (remounting.value) return;
  remounting.value = true;
  try {
    await apiJson('/api/sd/remount', { method: 'POST' });
    emit('toast', 'Storage remounted');
    curPath.value = '/';
    emit('refresh');
    await loadFiles();
  } catch (e) {
    emit('toast', `Storage error: ${(e as Error).message}`);
  } finally {
    remounting.value = false;
  }
}

async function openMkdirModal() {
  newFolderName.value = '';
  mkdirOpen.value = true;
  await nextTick();
  folderInput.value?.focus();
}

async function confirmMkdir() {
  const name = newFolderName.value.trim();
  if (!name) return;
  mkdirOpen.value = false;
  try {
    await apiJson('/api/mkdir', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ path: joinPath(name) }),
    });
    emit('toast', 'Folder created');
    await loadFiles();
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  }
}

function askDelete(path: string) {
  confirmState.value = {
    open: true,
    title: 'Delete Entry',
    message: `Permanently delete "${path}"?`,
    confirmLabel: 'Delete',
    action: async () => {
      await apiJson('/api/delete', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ path }),
      });
      emit('toast', `Deleted: ${path}`);
      emit('refresh');
      await loadFiles();
    },
  };
}

function askFormat() {
  confirmState.value = {
    open: true,
    title: 'Format Storage',
    message:
      'WARNING: All data on the active drive will be erased and formatted for MS-DOS.\n\nContinue?',
    confirmLabel: 'Format Now',
    action: async () => {
      emit('toast', 'Formatting storage...');
      await apiJson('/api/sd/format', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ confirm: true, label: props.status?.sd.label || 'OPENSVR' }),
      });
      emit('toast', 'Storage formatted successfully');
      curPath.value = '/';
      emit('refresh');
      await loadFiles();
    },
  };
}

async function runConfirmAction() {
  const fn = confirmState.value.action;
  confirmState.value.open = false;
  if (!fn) return;
  try {
    await fn();
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  }
}

async function uploadFiles(fileList: FileList) {
  const files = Array.from(fileList);
  uploading.value = true;
  let okCount = 0;

  for (let i = 0; i < files.length; i++) {
    const f = files[i];
    uploadLabel.value = `(${i + 1}/${files.length}) ${f.name}`;
    uploadPct.value = 0;
    try {
      await uploadWithProgress(`/api/upload?path=${encodeURIComponent(curPath.value)}`, 'file', f, (pct) => {
        uploadPct.value = pct;
      });
      okCount++;
    } catch (e) {
      emit('toast', `Upload failed (${f.name}): ${(e as Error).message}`);
    }
  }

  uploading.value = false;
  if (okCount > 0) {
    emit('toast', `Uploaded ${okCount} file(s)`);
    emit('refresh');
    await loadFiles();
  }
}

async function onDragEnd(event: {
  canceled: boolean;
  operation: {
    source: { data?: Record<string, unknown> } | null;
    target: { data?: Record<string, unknown> } | null;
  };
}) {
  if (event.canceled || !event.operation.source || !event.operation.target) {
    return;
  }
  const srcPath = event.operation.source.data?.path as string | undefined;
  const srcName = event.operation.source.data?.name as string | undefined;
  const targetDir = event.operation.target.data?.targetDir as string | undefined;
  if (!srcPath || !srcName || !targetDir) {
    return;
  }
  const dstPath = targetDir === '/' ? `/${srcName}` : `${targetDir}/${srcName}`;
  if (dstPath === srcPath) {
    return;
  }
  try {
    await apiJson('/api/move', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({ from: srcPath, to: dstPath }),
    });
    emit('toast', `Moved ${srcName} to ${targetDir}`);
    await loadFiles();
  } catch (e) {
    emit('toast', `Move failed: ${(e as Error).message}`);
  }
}

onMounted(loadFiles);
</script>
