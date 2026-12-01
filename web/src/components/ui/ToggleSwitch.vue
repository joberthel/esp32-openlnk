<template>
  <SwitchGroup as="div" class="flex items-center justify-between gap-4">
    <SwitchLabel class="cursor-pointer text-sm text-slate-200">
      {{ label }}
      <span v-if="description" class="block text-xs text-slate-400">{{ description }}</span>
    </SwitchLabel>
    <Switch
      :modelValue="modelValue"
      @update:modelValue="$emit('update:modelValue', $event)"
      :class="modelValue ? 'bg-amber-500' : 'bg-slate-700'"
      class="relative inline-flex h-6 w-11 shrink-0 cursor-pointer rounded-full border-2 border-transparent transition-colors"
    >
      <span
        :class="modelValue ? 'translate-x-5' : 'translate-x-0'"
        class="pointer-events-none inline-block h-5 w-5 rounded-full bg-white shadow-sm transition-transform"
      />
    </Switch>
  </SwitchGroup>
</template>

<script setup lang="ts">
import { Switch, SwitchGroup, SwitchLabel } from '@headlessui/vue';

defineProps<{
  modelValue: boolean;
  label: string;
  description?: string;
}>();

defineEmits<{
  'update:modelValue': [value: boolean];
}>();
</script>
