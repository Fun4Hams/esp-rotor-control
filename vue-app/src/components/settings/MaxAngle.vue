<template>
  <SettingCard :title="$t('settings.maxAngle.title')">
    <template #icon>
      <Icon icon="fa-solid fa-rotate-right"></Icon>
    </template>

    <template #content>
      <p class="txt-dark">
        {{ $t('settings.maxAngle.dscr') }}
      </p>

      <div class="flex-vst gap-half border-box">
        <label for="max-angle" class="small txt-dark">
          {{
            $t('settings.maxAngle.label', {
              min: settingsStore.maxAngleMin,
              max: settingsStore.maxAngleMax
            })
          }}
        </label>
        <div class="custom-angle">
          <input
            v-model.number="newAngle"
            id="max-angle"
            class="input-std-resp"
            :class="{ 'red-outline': !isNewAngleValid }"
            type="number"
            step="1"
            :min="settingsStore.maxAngleMin"
            :max="settingsStore.maxAngleMax"
            :disabled="settingsStore.isLockedByElse"
            @keyup.enter="apply()"
          />
          <button
            class="btn-std-resp bold"
            :title="$t('settings.maxAngle.btnDscr')"
            :disabled="
              settingsStore.isLockedByElse ||
              !isNewAngleValid ||
              newAngle === settingsStore.settings.maxAngle
            "
            @click="apply()"
          >
            <Icon icon="fa-solid fa-check"></Icon>&nbsp;{{ $t('commons.accept') }}
          </button>
        </div>
      </div>
    </template>
  </SettingCard>
</template>

<script setup>
import SettingCard from '@/components/settings/SettingCard.vue';
import { ref, computed, watch } from 'vue';
import { useSettingsStore } from '@/stores/settings';
const settingsStore = useSettingsStore();

const newAngle = ref(settingsStore.settings.maxAngle);
const isNewAngleValid = computed(() => settingsStore.isValidMaxAngle(newAngle.value));

function apply() {
  settingsStore.setMaxAngle(newAngle.value);
}

// Follow the angle set on the controller
watch(
  () => settingsStore.settings.maxAngle,
  (angle) => {
    newAngle.value = angle;
  }
);
</script>

<style lang="scss" scoped>
.custom-angle {
  display: grid;
  grid-template-columns: 1fr auto;
  gap: 0.5em;
}
</style>
