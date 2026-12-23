<template>
  <div class="flex flex-col gap-4">
    <div
      role="button"
      tabindex="0"
      :aria-label="ariaLabel"
      class="drop cursor-pointer"
      :class="{ 'drop-on': dragging }"
      @click="inputEl?.click()"
      @keydown.enter.self.prevent="inputEl?.click()"
      @keydown.space.self.prevent="inputEl?.click()"
      @dragenter.prevent="dragging = true"
      @dragover.prevent="dragging = true"
      @dragleave.prevent="dragging = false"
      @drop.prevent="onDrop"
    >
      <span class="hl">{{ cta }}</span>
      <span>
        or click to select<template v-if="allowDirectory">
          or
          <button type="button" class="link-btn" @click.stop="dirInputEl?.click()">select folder</button></template
        >.
      </span>
      <span v-if="hint" class="copy">{{ hint }}</span>
      <input ref="inputEl" type="file" :accept="accept" :multiple="multiple" class="hidden" @change="onPick" />
      <input
        v-if="allowDirectory"
        ref="dirInputEl"
        type="file"
        webkitdirectory
        multiple
        class="hidden"
        @change="onPickDir"
      />
    </div>

    <div v-if="progress?.active" class="flex flex-col gap-2">
      <div class="flex flex-wrap justify-between gap-x-4">
        <span class="min-w-0 break-all">{{ progress.label }}</span>
        <span>{{ progress.pct }}%</span>
      </div>
      <BlockMeter :pct="progress.pct" :label="progress.label" :cells="24" />
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref } from 'vue';
import BlockMeter from './BlockMeter.vue';

export interface UploadEntry {
  file: File;
  relativePath: string;
}

export interface UploadSelection {
  files: UploadEntry[];
  emptyDirs: string[];
}

const props = defineProps<{
  cta: string;
  hint?: string;
  accept?: string;
  multiple?: boolean;
  allowDirectory?: boolean;
  ariaLabel: string;
  progress?: {
    active: boolean;
    label: string;
    pct: number;
  };
}>();

const emit = defineEmits<{
  select: [files: FileList];
  selectItems: [selection: UploadSelection];
}>();

const dragging = ref(false);
const inputEl = ref<HTMLInputElement | null>(null);
const dirInputEl = ref<HTMLInputElement | null>(null);

function readAllDirectoryEntries(reader: FileSystemDirectoryReader): Promise<FileSystemEntry[]> {
  return new Promise((resolve, reject) => {
    const out: FileSystemEntry[] = [];
    const step = () => {
      reader.readEntries((batch) => {
        if (batch.length === 0) {
          resolve(out);
        } else {
          out.push(...batch);
          step();
        }
      }, reject);
    };
    step();
  });
}

async function traverseEntry(entry: FileSystemEntry, files: UploadEntry[], emptyDirs: string[]) {
  const rel = entry.fullPath.replace(/^\/+/, '') || entry.name;
  if (entry.isFile) {
    const file = await new Promise<File>((resolve, reject) => {
      (entry as FileSystemFileEntry).file(resolve, reject);
    });
    files.push({ file, relativePath: rel });
  } else if (entry.isDirectory) {
    const children = await readAllDirectoryEntries((entry as FileSystemDirectoryEntry).createReader());
    if (children.length === 0) {
      emptyDirs.push(rel);
    } else {
      for (const child of children) {
        await traverseEntry(child, files, emptyDirs);
      }
    }
  }
}

async function onDrop(e: DragEvent) {
  dragging.value = false;
  const dt = e.dataTransfer;
  if (!dt) return;

  if (props.allowDirectory && dt.items?.length) {
    const entries: FileSystemEntry[] = [];
    for (const item of Array.from(dt.items)) {
      const entry = item.webkitGetAsEntry?.();
      if (entry) entries.push(entry);
    }
    if (entries.length > 0) {
      const files: UploadEntry[] = [];
      const emptyDirs: string[] = [];
      for (const entry of entries) {
        await traverseEntry(entry, files, emptyDirs);
      }
      if (files.length > 0 || emptyDirs.length > 0) {
        emit('selectItems', { files, emptyDirs });
        return;
      }
    }
  }

  if (dt.files.length) {
    if (props.allowDirectory) {
      emit('selectItems', {
        files: Array.from(dt.files).map((file) => ({ file, relativePath: file.name })),
        emptyDirs: [],
      });
    } else {
      emit('select', dt.files);
    }
  }
}

function onPick(e: Event) {
  const el = e.target as HTMLInputElement;
  if (el.files?.length) {
    if (props.allowDirectory) {
      emit('selectItems', {
        files: Array.from(el.files).map((file) => ({ file, relativePath: file.name })),
        emptyDirs: [],
      });
    } else {
      emit('select', el.files);
    }
  }
  el.value = '';
}

function onPickDir(e: Event) {
  const el = e.target as HTMLInputElement;
  if (el.files?.length) {
    emit('selectItems', {
      files: Array.from(el.files).map((file) => ({
        file,
        relativePath: file.webkitRelativePath || file.name,
      })),
      emptyDirs: [],
    });
  }
  el.value = '';
}
</script>
