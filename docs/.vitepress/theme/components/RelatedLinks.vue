<script setup lang="ts">
import { withBase } from 'vitepress'

export interface RelatedItem {
  title: string
  description: string
  link: string
}

defineProps<{
  items: RelatedItem[]
  title?: string
}>()
</script>

<template>
  <div class="kt-related">
    <h2 class="kt-related-heading">{{ title || '相关文档' }}</h2>
    <div class="kt-related-grid">
      <a
        v-for="item in items"
        :key="item.link"
        :href="withBase(item.link)"
        class="kt-related-card"
      >
        <div class="kt-related-title">{{ item.title }}</div>
        <div class="kt-related-desc">{{ item.description }}</div>
      </a>
    </div>
  </div>
</template>
