<script setup lang="ts">
import { withBase } from 'vitepress'

export interface DocCardItem {
  title: string
  description: string
  link: string
  badge?: string
  external?: boolean
}

defineProps<{
  items: DocCardItem[]
  columns?: 2 | 3
}>()
</script>

<template>
  <div class="kt-card-grid" :class="columns === 2 ? 'kt-cols-2' : 'kt-cols-3'">
    <a
      v-for="item in items"
      :key="item.link"
      :href="item.external ? item.link : withBase(item.link)"
      :target="item.external ? '_blank' : undefined"
      :rel="item.external ? 'noopener noreferrer' : undefined"
      class="kt-card"
    >
      <div class="kt-card-head">
        <span class="kt-card-title">{{ item.title }}</span>
        <span v-if="item.badge" class="kt-card-badge">{{ item.badge }}</span>
      </div>
      <p class="kt-card-desc">{{ item.description }}</p>
      <span class="kt-card-arrow">{{ item.external ? '打开外链 ↗' : '阅读文档 →' }}</span>
    </a>
  </div>
</template>
