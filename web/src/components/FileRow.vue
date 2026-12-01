<template>
  <tr
    ref="rowEl"
    class="border-b border-slate-800/70 transition"
    :class="[
      isDragging ? 'opacity-40' : '',
      isDropTarget ? 'bg-amber-500/15 ring-1 ring-inset ring-amber-400' : 'hover:bg-slate-800/40',
    ]"
  >
    <td class="min-w-0 px-2.5 py-2 font-mono">
      <div class="flex min-w-0 items-center gap-2">
        <button
          ref="handleEl"
          type="button"
          :aria-label="`Drag ${item.name} to move`"
          title="Drag to move into folder"
          class="shrink-0 touch-none cursor-grab rounded p-1.5 text-slate-500 transition hover:bg-slate-800 hover:text-slate-200 active:cursor-grabbing"
        >
          <Bars2Icon aria-hidden="true" class="h-4 w-4" />
        </button>

        <button
          v-if="item.is_dir"
          type="button"
          :aria-label="`Open folder ${item.name}`"
          class="flex min-w-0 items-center gap-2 text-left text-amber-300 hover:text-amber-200 hover:underline"
          @click="$emit('openDir', fullPath)"
        >
          <FolderIcon aria-hidden="true" class="h-4 w-4 shrink-0 text-amber-400" />
          <span class="truncate">{{ item.name }}</span>
        </button>

        <a
          v-else
          :href="`/api/download?path=${encodeURIComponent(fullPath)}`"
          class="flex min-w-0 items-center gap-2 text-slate-100 hover:text-amber-400 hover:underline"
        >
          <DocumentIcon aria-hidden="true" class="h-4 w-4 shrink-0 text-slate-400" />
          <span class="min-w-0">
            <span class="block truncate">{{ item.name }}</span>
            <span class="block text-[11px] text-slate-400 sm:hidden">{{ formatBytes(item.size) }}</span>
          </span>
        </a>
      </div>
    </td>

    <td class="hidden px-2.5 py-2 font-mono text-xs text-slate-400 sm:table-cell">
      {{ item.is_dir ? 'DIR' : formatBytes(item.size) }}
    </td>

    <td class="px-2.5 py-2">
      <div class="flex justify-end gap-1.5">
        <BaseButton
          v-if="!item.is_dir"
          size="sm"
          class="min-h-8 min-w-8 sm:min-h-0 sm:min-w-0"
          :aria-label="`Download ${item.name}`"
          :href="`/api/download?path=${encodeURIComponent(fullPath)}`"
        >
          <ArrowDownTrayIcon aria-hidden="true" class="h-3.5 w-3.5" />
          <span class="hidden sm:inline">Download</span>
        </BaseButton>
        <BaseButton
          size="sm"
          class="min-h-8 min-w-8 sm:min-h-0 sm:min-w-0"
          :aria-label="`Rename ${item.name}`"
          @click="$emit('rename', item)"
        >
          <PencilSquareIcon aria-hidden="true" class="h-3.5 w-3.5" />
          <span class="hidden sm:inline">Rename</span>
        </BaseButton>
        <BaseButton
          variant="danger"
          size="sm"
          class="min-h-8 min-w-8 sm:min-h-0 sm:min-w-0"
          :aria-label="`Delete ${item.name}`"
          @click="$emit('delete', fullPath)"
        >
          <TrashIcon aria-hidden="true" class="h-3.5 w-3.5" />
          <span class="hidden sm:inline">Delete</span>
        </BaseButton>
      </div>
    </td>
  </tr>
</template>

<script setup lang="ts">
import { ref } from 'vue';
import { useDraggable, useDroppable } from '@dnd-kit/vue';
import {
  ArrowDownTrayIcon,
  Bars2Icon,
  DocumentIcon,
  FolderIcon,
  PencilSquareIcon,
  TrashIcon,
} from '@heroicons/vue/20/solid';
import BaseButton from './ui/BaseButton.vue';
import { formatBytes, type FileEntry } from '../api';

const props = defineProps<{
  item: FileEntry;
  fullPath: string;
}>();

defineEmits<{
  openDir: [path: string];
  rename: [item: FileEntry];
  delete: [path: string];
}>();

const rowEl = ref<HTMLElement | null>(null);
const handleEl = ref<HTMLElement | null>(null);

const { isDragging } = useDraggable({
  id: () => `drag:${props.fullPath}`,
  element: rowEl,
  handle: handleEl,
  data: () => ({
    path: props.fullPath,
    name: props.item.name,
    isDir: props.item.is_dir,
  }),
});

const { isDropTarget } = useDroppable({
  id: () => `drop:${props.fullPath}`,
  element: rowEl,
  disabled: () => !props.item.is_dir || Boolean(isDragging.value),
  data: () => ({ targetDir: props.fullPath }),
});
</script>
