<template>
  <TransitionRoot :show="open" as="template">
    <Dialog @close="$emit('cancel')" class="relative z-50">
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
          <DialogPanel class="w-full max-w-md rounded-xl border border-slate-700 bg-slate-900 p-5 shadow-2xl">
            <DialogTitle class="text-base font-semibold text-slate-100">
              {{ title }}
            </DialogTitle>
            <DialogDescription class="mt-2 whitespace-pre-line text-sm text-slate-300">
              {{ message }}
            </DialogDescription>
            <div class="mt-5 flex justify-end gap-2">
              <BaseButton @click="$emit('cancel')">Cancel</BaseButton>
              <BaseButton :variant="danger ? 'danger' : 'primary'" @click="$emit('confirm')">
                {{ confirmLabel }}
              </BaseButton>
            </div>
          </DialogPanel>
        </TransitionChild>
      </div>
    </Dialog>
  </TransitionRoot>
</template>

<script setup lang="ts">
import { Dialog, DialogDescription, DialogPanel, DialogTitle, TransitionChild, TransitionRoot } from '@headlessui/vue';
import BaseButton from './ui/BaseButton.vue';

defineProps<{
  open: boolean;
  title: string;
  message: string;
  confirmLabel?: string;
  danger?: boolean;
}>();

defineEmits<{
  confirm: [];
  cancel: [];
}>();
</script>
