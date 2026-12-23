<template>
  <div class="flex flex-col gap-8">
    <!-- Storage Status Banner -->
    <AlertBanner v-if="status?.sd.health === 'no_card'" tone="err">
      No SD card or internal flash available. Insert a microSD card and click Remount.
      <template #action>
        <BaseButton :loading="remounting" loading-label="Checking..." @click="remountSd">
          Remount
        </BaseButton>
      </template>
    </AlertBanner>

    <AlertBanner v-else-if="status?.sd.health === 'not_fat16'" tone="warn">
      SD card detected ({{ formatBytes(status.sd.card_bytes) }}), but
      <strong>not MS-DOS FAT16 (&le; 2 GB)</strong>.
      <template #action>
        <BaseButton variant="primary" @click="formatOpen = true">
          Format as FAT16
        </BaseButton>
      </template>
    </AlertBanner>

    <AlertBanner v-else-if="status?.sd.backend === 'flash'" tone="ok" label="NOTE">
      No SD card detected - using <strong>Internal ESP32 Flash (~832 KB FAT12)</strong> as fallback drive.
      <template #action>
        <BaseButton :loading="remounting" loading-label="Checking..." @click="remountSd">
          Check SD
        </BaseButton>
      </template>
    </AlertBanner>

    <!-- Main File Manager Window -->
    <BaseCard :title="winTitle" tone="blue">
      <div class="flex flex-wrap items-center justify-between gap-x-4 gap-y-2">
        <BreadcrumbNav :root-label="`${status?.sd.drive_letter || 'C'}:`" :path="curPath" @navigate="openDir" />
        <div class="btn-row">
          <BaseButton @click="openMkdirModal">New folder</BaseButton>
          <BaseButton :loading="remounting" loading-label="Checking..." @click="remountSd">Remount</BaseButton>
        </div>
      </div>

      <!-- File Table with @dnd-kit/vue Drag & Drop Move -->
      <DragDropProvider @dragEnd="onDragEnd">
        <table class="dir">
          <caption class="sr-only">
            Files and folders in
            {{ curPath }}
          </caption>
          <thead>
            <tr>
              <th scope="col" class="sm:w-[40%]">Name</th>
              <th scope="col" class="hidden w-[22%] text-right sm:table-cell">Size</th>
              <th scope="col" class="text-right sm:w-[38%]">Actions</th>
            </tr>
          </thead>
          <tbody>
            <ParentDirRow v-if="curPath !== '/'" :parent-path="parentPath" @navigate="openDir" />
            <tr v-if="loadingFiles">
              <td colspan="3" class="!border-l-0 py-4">Loading...</td>
            </tr>
            <tr v-else-if="filesError">
              <td colspan="3" class="!border-l-0 py-4 text-yellow">Error: {{ filesError }}</td>
            </tr>
            <tr v-else-if="sortedEntries.length === 0">
              <td colspan="3" class="!border-l-0 py-4">Directory is empty</td>
            </tr>
            <FileRow
              v-for="item in sortedEntries"
              v-else
              :key="item.name"
              :item="item"
              :full-path="joinPath(item.name)"
              @open-dir="openDir"
              @rename="openRenameModal"
              @delete="askDelete"
            />
          </tbody>
        </table>

        <DragOverlay>
          <template #default="{ source }">
            <div v-if="source" class="ghost">
              {{ (source.data as { name?: string }).name || 'Moving...' }}
            </div>
          </template>
        </DragOverlay>
      </DragDropProvider>

      <div class="flex flex-wrap justify-between gap-x-8 gap-y-2">
        <span>{{ summary }}</span>
        <span v-if="status && status.sd.total_bytes > 0" class="flex flex-wrap gap-x-4 gap-y-2">
          <BlockMeter :pct="usedPct" :label="`${usedPct} percent of the drive is used`" />
          <span>{{ formatBytes(status.sd.free_bytes) }} free of {{ formatBytes(status.sd.total_bytes) }}</span>
        </span>
      </div>

      <FileDropzone
        cta="Drop files or folders here"
        hint="Names are shortened to 8.3 format. Several files and whole folders work."
        aria-label="Upload files or folders to active drive"
        :multiple="true"
        :allow-directory="true"
        :progress="{ active: uploading, label: uploadLabel, pct: uploadPct }"
        @select-items="uploadItems"
      />
    </BaseCard>

    <TextInputDialog
      :open="mkdirOpen"
      title="Create New Folder"
      description="Name will be normalized to MS-DOS 8.3 format."
      label="Folder name"
      placeholder="GAMES"
      confirm-label="Create"
      dos-mode="folder"
      :maxlength="8"
      @confirm="confirmMkdir"
      @cancel="mkdirOpen = false"
    />

    <TextInputDialog
      :open="renameOpen"
      :title="`Rename ${renameTarget?.is_dir ? 'Folder' : 'File'}`"
      description="Name will be normalized to MS-DOS 8.3 format."
      label="New name"
      :initial-value="renameTarget?.name || ''"
      confirm-label="Rename"
      :dos-mode="renameTarget?.is_dir ? 'folder' : 'file'"
      :maxlength="renameTarget?.is_dir ? 8 : 12"
      @confirm="confirmRename"
      @cancel="renameOpen = false"
    />

    <FormatStorageDialog
      :open="formatOpen"
      :is-flash="status?.sd.backend === 'flash'"
      :card-bytes="status?.sd.card_bytes"
      @confirm="runFormat"
      @cancel="formatOpen = false"
    />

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
import { computed, onMounted, ref } from 'vue';
import { DragDropProvider, DragOverlay } from '@dnd-kit/vue';
import AlertBanner from './ui/AlertBanner.vue';
import BaseButton from './ui/BaseButton.vue';
import BaseCard from './ui/BaseCard.vue';
import BlockMeter from './ui/BlockMeter.vue';
import BreadcrumbNav from './ui/BreadcrumbNav.vue';
import FileDropzone, { type UploadSelection } from './ui/FileDropzone.vue';
import TextInputDialog from './ui/TextInputDialog.vue';
import FileRow from './FileRow.vue';
import ParentDirRow from './ParentDirRow.vue';
import ConfirmDialog from './ConfirmDialog.vue';
import FormatStorageDialog from './FormatStorageDialog.vue';
import { apiJson, formatBytes, formatCount, uploadWithProgress, type FileEntry, type SystemStatus } from '../api';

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

const remounting = ref(false);
const uploading = ref(false);
const uploadLabel = ref('');
const uploadPct = ref(0);

const mkdirOpen = ref(false);
const renameOpen = ref(false);
const renameTarget = ref<FileEntry | null>(null);
const formatOpen = ref(false);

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

const winTitle = computed(() => {
  const s = props.status?.sd;
  return `${s?.drive_letter || 'C'}:\\ ${s?.label || (s?.backend === 'flash' ? 'FLASH' : 'SD CARD')}`;
});

const summary = computed(() => {
  if (loadingFiles.value || filesError.value) return '';
  const dirs = entries.value.filter((e) => e.is_dir).length;
  const files = entries.value.length - dirs;
  const bytes = entries.value.reduce((sum, e) => sum + (e.is_dir ? 0 : e.size), 0);
  return `${files} ${files === 1 ? 'file' : 'files'}, ${dirs} ${dirs === 1 ? 'folder' : 'folders'}, ${formatCount(bytes)} bytes`;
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

function openMkdirModal() {
  mkdirOpen.value = true;
}

async function confirmMkdir(name: string) {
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

function openRenameModal(item: FileEntry) {
  renameTarget.value = item;
  renameOpen.value = true;
}

async function confirmRename(newName: string) {
  renameOpen.value = false;
  const target = renameTarget.value;
  if (!target || newName === target.name) return;
  try {
    await apiJson('/api/move', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        from: joinPath(target.name),
        to: joinPath(newName),
      }),
    });
    emit('toast', `Renamed ${target.name}`);
    await loadFiles();
  } catch (e) {
    emit('toast', `Rename failed: ${(e as Error).message}`);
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

async function runFormat(sizeMb: number) {
  formatOpen.value = false;
  emit('toast', 'Formatting storage...');
  try {
    await apiJson('/api/sd/format', {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify({
        confirm: true,
        label: props.status?.sd.label || 'OPENLNK',
        size_mb: sizeMb,
      }),
    });
    emit('toast', 'Storage formatted successfully');
    curPath.value = '/';
    emit('refresh');
    await loadFiles();
  } catch (e) {
    emit('toast', `Error: ${(e as Error).message}`);
  }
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

async function uploadItems(selection: UploadSelection) {
  const { files, emptyDirs } = selection;
  if (files.length === 0 && emptyDirs.length === 0) return;

  uploading.value = true;
  let okCount = 0;
  let dirCount = 0;

  for (const dir of emptyDirs) {
    try {
      await apiJson('/api/mkdir', {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ path: joinPath(dir) }),
      });
      dirCount++;
    } catch (e) {
      const msg = (e as Error).message;
      if (!msg.includes('already exists')) {
        emit('toast', `Folder failed (${dir}): ${msg}`);
      }
    }
  }

  for (let i = 0; i < files.length; i++) {
    const { file, relativePath } = files[i];
    const slash = relativePath.lastIndexOf('/');
    const subDir = slash > 0 ? relativePath.slice(0, slash) : '';
    const targetDir = subDir ? joinPath(subDir) : curPath.value;

    uploadLabel.value = `(${i + 1}/${files.length}) ${relativePath}`;
    uploadPct.value = 0;
    try {
      await uploadWithProgress(`/api/upload?path=${encodeURIComponent(targetDir)}`, 'file', file, (pct) => {
        uploadPct.value = pct;
      });
      okCount++;
    } catch (e) {
      emit('toast', `Upload failed (${relativePath}): ${(e as Error).message}`);
    }
  }

  uploading.value = false;
  if (okCount > 0 || dirCount > 0) {
    if (okCount > 0 && dirCount > 0) {
      emit('toast', `Uploaded ${okCount} file(s) and ${dirCount} empty folder(s)`);
    } else if (okCount > 0) {
      emit('toast', `Uploaded ${okCount} file(s)`);
    } else {
      emit('toast', `Created ${dirCount} folder(s)`);
    }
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
