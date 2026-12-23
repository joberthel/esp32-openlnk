<template>
  <Dialog :open="open" class="relative z-50" @close="$emit('cancel')">
    <div class="fixed inset-0 bg-black/60" aria-hidden="true" />
    <div class="fixed inset-0 flex items-start justify-center overflow-y-auto p-4 pt-16 sm:items-center sm:pt-4">
      <DialogPanel class="win w-full max-w-md">
        <DialogTitle as="h2" class="ttl">{{ title }}</DialogTitle>
        <DialogDescription v-if="description" as="p" class="copy whitespace-pre-line" :class="descriptionClass">
          {{ description }}
        </DialogDescription>
        <slot />
        <div class="btn-row justify-end">
          <slot name="actions" />
        </div>
      </DialogPanel>
    </div>
  </Dialog>
</template>

<script setup lang="ts">
import { Dialog, DialogDescription, DialogPanel, DialogTitle } from '@headlessui/vue';

defineProps<{
  open: boolean;
  title: string;
  description?: string;
  descriptionClass?: string;
}>();

defineEmits<{
  cancel: [];
}>();
</script>
