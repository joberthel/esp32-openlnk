<template>
  <tr
    ref="rowEl"
    class="border-b border-slate-800/70 transition"
    :class="[
      isDragging ? 'opacity-40' : '',
      isDropTarget ? 'bg-amber-500/15 ring-1 ring-inset ring-amber-400' : 'hover:bg-slate-800/40',
    ]"
  >
    <td class="px-2.5 py-2 font-mono">
      <div class="flex items-center gap-2">
        <button
          ref="handleEl"
          type="button"
          :aria-label="`Drag ${item.name} to move`"
          title="Drag to move into folder"
          class="shrink-0 cursor-grab rounded px-1 py-0.5 text-slate-500 transition hover:bg-slate-800 hover:text-slate-200 active:cursor-grabbing"
        >
          <span aria-hidden="true">::</span>
        </button>

        <button
          v-if="item.is_dir"
          type="button"
          :aria-label="`Open folder ${item.name}`"
          class="flex items-center gap-2 text-left text-amber-300 hover:text-amber-200 hover:underline"
          @click="$emit('openDir', fullPath)"
        >
          <span aria-hidden="true">[DIR]</span>
          <span>{{ item.name }}</span>
        </button>

        <a
          v-else
          :href="`/api/download?path=${encodeURIComponent(fullPath)}`"
          class="text-slate-100 hover:text-amber-400 hover:underline"
        >
          {{ item.name }}
        </a>
      </div>
    </td>

    <td class="px-2.5 py-2 font-mono text-xs text-slate-400">
      {{ item.is_dir ? 'DIR' : formatBytes(item.size) }}
    </td>

    <td class="px-2.5 py-2">
      <div class="flex justify-end gap-1.5">
        <BaseButton
          v-if="!item.is_dir"
          size="sm"
          :aria-label="`Download ${item.name}`"
          :href="`/api/download?path=${encodeURIComponent(fullPath)}`"
        >
          Download
        </BaseButton>
        <BaseButton
          variant="danger"
          size="sm"
          :aria-label="`Delete ${item.name}`"
          @click="$emit('delete', fullPath)"
        >
          Delete
        </BaseButton>
      </div>
    </td>
  </tr>
</template>

<script setup lang="ts">
import { ref } from 'vue';
import { useDraggable, useDroppable } from '@dnd-kit/vue';
import BaseButton from './ui/BaseButton.vue';
import { formatBytes, type FileEntry } from '../api';

const props = defineProps<{
  item: FileEntry;
  fullPath: string;
}>();

defineEmits<{
  openDir: [path: string];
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
