<template>
  <tr
    ref="rowEl"
    class="border-b border-slate-800/70 transition"
    :class="isDropTarget ? 'bg-amber-500/15 ring-1 ring-inset ring-amber-400' : 'hover:bg-slate-800/40'"
  >
    <td class="px-2.5 py-2 font-mono" colspan="3">
      <button
        type="button"
        :aria-label="`Go up to ${parentPath === '/' ? 'root' : parentPath}`"
        class="flex items-center gap-2 text-left text-sky-400 hover:text-sky-300 hover:underline"
        @click="$emit('navigate', parentPath)"
      >
        <ArrowUturnLeftIcon aria-hidden="true" class="h-4 w-4 shrink-0" />
        <span>..</span>
        <span v-if="isDropTarget" class="ml-2 font-sans text-xs font-medium text-amber-300">
          Drop here to move to {{ parentPath }}
        </span>
      </button>
    </td>
  </tr>
</template>

<script setup lang="ts">
import { ref } from 'vue';
import { useDroppable } from '@dnd-kit/vue';
import { ArrowUturnLeftIcon } from '@heroicons/vue/20/solid';

const props = defineProps<{
  parentPath: string;
}>();

defineEmits<{
  navigate: [path: string];
}>();

const rowEl = ref<HTMLElement | null>(null);

const { isDropTarget } = useDroppable({
  id: () => `drop:${props.parentPath}`,
  element: rowEl,
  data: () => ({ targetDir: props.parentPath }),
});
</script>
