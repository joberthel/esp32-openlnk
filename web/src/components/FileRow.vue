<template>
  <tr ref="rowEl" :class="{ 'row-drop': isDropTarget, 'row-drag': isDragging }">
    <td class="min-w-0">
      <div class="flex min-w-0 items-center gap-1">
        <button
          ref="handleEl"
          type="button"
          :aria-label="`Drag ${item.name} to move`"
          title="Drag to move into folder"
          class="grip"
        >
          &equiv;
        </button>

        <button
          v-if="item.is_dir"
          type="button"
          :aria-label="`Open folder ${item.name}`"
          class="nm min-w-0 bg-transparent text-white"
          @click="$emit('openDir', fullPath)"
        >
          {{ item.name }}
        </button>

        <a v-else :href="downloadUrl" class="nm min-w-0 text-cyan">{{ item.name }}</a>
      </div>
      <div class="pl-7 sm:hidden">{{ sizeLabel }}</div>
      <div v-if="isDropTarget && item.is_dir" class="pl-7 sm:hidden">Drop here to move into {{ item.name }}</div>
    </td>

    <td class="hidden text-right sm:table-cell">{{ sizeLabel }}</td>

    <td>
      <div class="flex justify-end">
        <a v-if="!item.is_dir" :href="downloadUrl" class="act hidden sm:inline-flex" :aria-label="`Download ${item.name}`">
          Download
        </a>
        <button type="button" class="act" :aria-label="`Rename ${item.name}`" @click="$emit('rename', item)">
          <span class="sm:hidden">Ren</span><span class="hidden sm:inline">Rename</span>
        </button>
        <button type="button" class="act" :aria-label="`Delete ${item.name}`" @click="$emit('delete', fullPath)">
          <span class="sm:hidden">Del</span><span class="hidden sm:inline">Delete</span>
        </button>
      </div>
    </td>
  </tr>
</template>

<script setup lang="ts">
import { computed, ref } from 'vue';
import { useDraggable, useDroppable } from '@dnd-kit/vue';
import { formatCount, type FileEntry } from '../api';

const props = defineProps<{
  item: FileEntry;
  fullPath: string;
}>();

defineEmits<{
  openDir: [path: string];
  rename: [item: FileEntry];
  delete: [path: string];
}>();

const downloadUrl = computed(() => `/api/download?path=${encodeURIComponent(props.fullPath)}`);
const sizeLabel = computed(() => (props.item.is_dir ? '►SUB-DIR◄' : formatCount(props.item.size)));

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
