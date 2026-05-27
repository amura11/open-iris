<script lang="ts">
    import { ZapIcon, ListIcon, BookmarkIcon, CircleDashedIcon, ChevronDownIcon, ChevronUpIcon, PencilIcon, XIcon, Trash2Icon, GripVerticalIcon } from '@lucide/svelte';
    import type { SequenceStep } from '@model/configurator-types.ts';
    import { configuratorStore } from '@stores/configurator-store.svelte.ts';
    import type { AssignmentKind } from '@utils/assignment-display.ts';

    interface Props {
        title:          string;
        subtitle:       string | null;
        kind:           AssignmentKind;
        steps?:         SequenceStep[];
        showDragHandle?: boolean;
        onEdit:         () => void;
        onClear?:       () => void;
        onDelete?:      () => void;
    }

    let { title, subtitle, kind, steps = [], showDragHandle = false, onEdit, onClear, onDelete }: Props = $props();

    let showClearConfirm = $state(false);
    let stepsExpanded    = $state(false);

    function resolveStepLabel(step: SequenceStep): string {
        if (step.kind === 'device') {
            return step.deviceFunction.name;
        }

        if (step.kind === 'navigate') {
            const state = configuratorStore.states.find(s => s.id === step.targetStateId);
            return `Navigate → ${state?.name ?? 'Unknown'}`;
        }

        if (step.kind === 'pause') {
            return `Pause ${step.durationMs}ms`;
        }

        return 'Power off active';
    }

    function resolveStepDeviceName(step: SequenceStep): string {
        if (step.kind === 'device') {
            return step.device.name;
        }

        return 'System';
    }

    function handleConfirmClear() {
        showClearConfirm = false;
        onClear?.();
    }
</script>

<div class="card flex flex-col gap-3 rounded-lg border border-surface-200-800 p-3">
    <div class="flex items-center gap-3">
        {#if showDragHandle}
            <GripVerticalIcon class="size-4 text-surface-400-500 shrink-0 cursor-grab" />
        {/if}
        <div class="icon-box icon-{kind} shrink-0">
            {#if kind === 'single_action'}
                <ZapIcon class="size-4" />
            {:else if kind === 'anonymous_sequence'}
                <ListIcon class="size-4" />
            {:else if kind === 'named_sequence'}
                <BookmarkIcon class="size-4" />
            {:else}
                <CircleDashedIcon class="size-4" />
            {/if}
        </div>

        <div class="flex-1 min-w-0">
            <p class="m-0 text-sm font-medium truncate">{title}</p>
            {#if subtitle !== null}
                <p class="m-0 text-xs text-surface-500-400 truncate">{subtitle}</p>
            {/if}
        </div>

        {#if steps.length > 0}
            <button
                class="btn-icon hover:preset-tonal shrink-0"
                title={stepsExpanded ? 'Hide steps' : 'Show steps'}
                onclick={() => { stepsExpanded = !stepsExpanded; }}
            >
                {#if stepsExpanded}
                    <ChevronUpIcon class="size-4" />
                {:else}
                    <ChevronDownIcon class="size-4" />
                {/if}
            </button>
        {/if}
    </div>

    {#if stepsExpanded}
        <div class="flex flex-col gap-1">
            {#each steps as step, index}
                <div class="step-row flex items-center gap-2 px-2 py-1">
                    <span class="text-xs text-surface-500-400 tabular-nums w-4 text-right shrink-0">{index + 1}</span>
                    <span class="text-xs flex-1 min-w-0 truncate">{resolveStepLabel(step)}</span>
                    <span class="text-xs text-surface-500-400 shrink-0">{resolveStepDeviceName(step)}</span>
                </div>
            {/each}
        </div>
    {/if}

    {#if showClearConfirm}
        <div class="flex flex-col gap-2">
            <p class="m-0 text-sm">Clear this assignment?</p>
            <div class="flex justify-end gap-2">
                <button class="btn btn-sm preset-tonal" onclick={() => { showClearConfirm = false; }}>
                    <XIcon class="size-3.5" />Cancel
                </button>
                <button class="btn btn-sm preset-outlined-error-500" onclick={handleConfirmClear}>
                    <XIcon class="size-3.5" />Clear
                </button>
            </div>
        </div>
    {:else}
        <div class="flex justify-end gap-2">
            {#if onClear}
                <button class="btn btn-sm preset-tonal" onclick={() => { showClearConfirm = true; }}>
                    <XIcon class="size-3.5" />Clear
                </button>
            {/if}
            {#if onDelete}
                <button class="btn btn-sm preset-outlined-error-500" onclick={onDelete}>
                    <Trash2Icon class="size-3.5" />Delete
                </button>
            {/if}
            <button class="btn btn-sm preset-filled-primary-500" onclick={onEdit}>
                <PencilIcon class="size-3.5" />Edit
            </button>
        </div>
    {/if}
</div>

<style>
    .icon-box {
        width:           36px;
        height:          36px;
        border-radius:   var(--radius-base);
        display:         flex;
        align-items:     center;
        justify-content: center;
        flex-shrink:     0;
    }

    .icon-unassigned {
        background: light-dark(var(--color-surface-200), var(--color-surface-700));
        color:      light-dark(var(--color-surface-500), var(--color-surface-400));
    }

    .icon-single_action {
        background: color-mix(in oklab, var(--color-primary-500) 15%, transparent);
        color:      light-dark(var(--color-primary-600), var(--color-primary-400));
    }

    .icon-anonymous_sequence {
        background: color-mix(in oklab, var(--color-warning-500) 15%, transparent);
        color:      light-dark(var(--color-warning-600), var(--color-warning-400));
    }

    .icon-named_sequence {
        background: color-mix(in oklab, var(--color-success-500) 15%, transparent);
        color:      light-dark(var(--color-success-600), var(--color-success-400));
    }

    .step-row {
        border:        1px solid light-dark(var(--color-surface-200), var(--color-surface-700));
        border-radius: var(--radius-base);
        background:    light-dark(var(--color-surface-50), var(--color-surface-900));
    }
</style>
