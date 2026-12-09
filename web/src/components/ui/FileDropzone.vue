<template>
  <div>
    <div
      role="button"
      tabindex="0"
      :aria-label="ariaLabel"
      class="cursor-pointer rounded-xl border-2 border-dashed p-4 text-center transition sm:p-6"
      :class="dragging ? 'border-amber-400 bg-amber-500/10' : 'border-slate-700 bg-slate-950/50 hover:border-slate-600'"
      @click="inputEl?.click()"
      @keydown.enter.prevent="inputEl?.click()"
      @keydown.space.prevent="inputEl?.click()"
      @dragenter.prevent="dragging = true"
      @dragover.prevent="dragging = true"
      @dragleave.prevent="dragging = false"
      @drop.prevent="onDrop"
    >
      <ArrowUpTrayIcon aria-hidden="true" class="mx-auto mb-2 h-7 w-7 text-amber-400/80" />
      <p class="text-sm text-slate-200">
        <span class="font-semibold text-amber-400">{{ cta }}</span> or click to select
        <template v-if="allowDirectory">
          ·
          <button
            type="button"
            class="font-semibold text-amber-400 underline decoration-amber-400/50 underline-offset-2 hover:text-amber-300"
            @click.stop="dirInputEl?.click()"
          >
            select folder
          </button>
        </template>
      </p>
      <p v-if="hint" class="mt-1 text-xs text-slate-400">{{ hint }}</p>
      <input
        ref="inputEl"
        type="file"
        :accept="accept"
        :multiple="multiple"
        class="hidden"
        @change="onPick"
      />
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

    <div v-if="progress?.active" class="mt-3 space-y-1.5">
      <div class="flex justify-between text-xs text-slate-400">
        <span>{{ progress.label }}</span>
        <span class="font-mono">{{ progress.pct }}%</span>
      </div>
      <div
        role="progressbar"
        :aria-valuenow="progress.pct"
        aria-valuemin="0"
        aria-valuemax="100"
        :aria-label="progress.label"
        class="h-2 overflow-hidden rounded-full border border-slate-800 bg-slate-950"
      >
        <div class="h-full bg-amber-500 transition-all duration-150" :style="{ width: `${progress.pct}%` }" />
      </div>
    </div>
  </div>
</template>

<script setup lang="ts">
import { ref } from 'vue';
import { ArrowUpTrayIcon } from '@heroicons/vue/24/outline';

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
