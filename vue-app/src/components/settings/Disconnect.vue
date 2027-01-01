<template>
  <SettingCard :title="$t('settings.network.title')">
    <template #icon>
      <Icon icon="fa-solid fa-wifi"></Icon>
    </template>

    <template #action>
      <button
        class="btn-std-resp bold flex-cc"
        :title="$t('settings.network.disconnectDscr')"
        ref="disconnectBtn"
        @click="disconnect($event)"
        :disabled="demo"
      >
      <span v-if="!waitingForDisconnect">{{ $t('settings.network.disconnect') }}</span>
       <Icon icon="fa-solid fa-spinner" class="spin" v-else></Icon>
      </button>
    </template>

    <template #content>
      <div class="flex-hc gap-one" style="width: 100%">
        <span class="flex-grow no-wrap-ellip larger">{{ settingsStore.settings.ssid }}</span>
        <span class="smaller" :class="{ alert: isWeak }">RSSI:&nbsp;{{ settingsStore.settings.rssi }}&nbsp;dBm</span>
      </div>
      <p class="small alert" v-if="isWeak">{{ $t('settings.network.weak') }}</p>
      <div class="border-box flex-vst gap-one">
        <div class="flex-csp gap-one" v-for="row in rows" :key="row.key">
          <span class="txt-dark">{{ $t('settings.network.' + row.key) }}</span>
          <span class="r-align">{{ row.value }}</span>
        </div>
      </div>
      <hr />
      <p class="txt-dark" style="">
        <b>{{ $t('settings.network.attention') }}!</b><br />
        {{ $t('settings.network.dscr') }}
      </p>
    </template>
  </SettingCard>
</template>

<script setup>
import { deviceUrl } from '@/basePath';
import SettingCard from '@/components/settings/SettingCard.vue';
import { useSettingsStore } from '@/stores/settings';
import { useRouter } from 'vue-router';
import { computed, ref } from 'vue';
import { useI18n } from "vue-i18n";

const { t } = useI18n();
const settingsStore = useSettingsStore();
const router = useRouter();

const disconnectBtn = ref(null);
const waitingForDisconnect = ref(false);

const demo = (import.meta.env.MODE === 'demo') ? true : false;

// Below this signal packets get lost regularly
const isWeak = computed(() => Number(settingsStore.settings.rssi) < -75);

// Access point and last loss of the connection
const rows = computed(() => {
  const s = settingsStore.settings;
  const list = [
    { key: 'accessPoint', value: s.wifiBssid ? `${s.wifiBssid} (${t('settings.network.channel')} ${s.wifiChannel})` : '--' },
    { key: 'drops', value: s.wifiDrops }
  ];
  if (s.wifiDrops > 0) {
    list.push(
      { key: 'lastDrop', value: t('settings.network.minutesAgo', { n: s.wifiDropMinutes }) },
      { key: 'outage', value: `${s.wifiOutageSeconds} s` },
      { key: 'dropReason', value: s.wifiDropReason || t('settings.network.unknown') }
    );
  }
  return list;
});

// Request confirmation before sending disconnect request
function disconnect(event) {
  if (demo) return;
  if (confirm(t('settings.network.alert'))) {
    disconnectBtn.value.style.width = String(disconnectBtn.value.offsetWidth) + 'px';
    waitingForDisconnect.value = true;
    fetch(deviceUrl('disconnect'))
      .then(() => {
        router.push({ name: 'disconnect' });
      })
      .catch(() => {
        router.push({ name: 'disconnect-failed' });
      });
  }
}
</script>

<style lang="scss" scoped>

</style>
