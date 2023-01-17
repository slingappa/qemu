/*
 * Copyright (C) 2021, Philipp Tomsich <philipp.tomsich@vrull.eu>
 *
 * Collect data on all translated and executed blocks to support out-of-band
 * analysis for the following use-cases:
 *  - hot-block analysis
 *    + by invocation count
 *    + by executed instructions
 *  - hot-functions
 *    + by invocation count
 *    + by executed instructions
 *  - instruction histograms
 *  - dynamic instruction count
 *
 * License: GNU GPL, version 2 or later.
 *          See the COPYRIGHT file in the top-level directory.
 */

#include <inttypes.h>
#include <assert.h>
#include <stdlib.h>
#include <inttypes.h>
#include <string.h>
#include <unistd.h>
#include <stdio.h>
#include <glib.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

/* Plugins need to take care of their own locking */
static GMutex lock;
static GHashTable *blocks;

FILE *outfile = NULL;
int record_bb_trace = 0;

#define MNEMONIC_SZ 20

/*
 * Counting Structure
 *
 * The internals of the TCG are not exposed to plugins so we can only
 * get the starting PC for each block. We cheat this slightly by
 * xor'ing the number of instructions to the hash to help
 * differentiate.
 */
typedef struct qemu_insn {
    size_t   len;
    uint64_t data;
    const char* disasm;
    uint64_t addr;
} Insn;

typedef struct BasicBlock {
    uint64_t     start_addr;
    struct qemu_plugin_scoreboard *exec_count;
    uint64_t     trans_count;
    uint64_t     n_insns;
    Insn        *insns;
    const char  *symbol;
    struct BasicBlock *next;
} Block;

typedef struct FunctionCount {
    // TODO: count function entries/calls.
    uint64_t    dyn_insn_count;
    const char  *symbol;
} FunctionCount;

typedef struct InsnCount {
    uint64_t    count;
    char        mnemonic[MNEMONIC_SZ];
} InsnCount;

static void exec_count_free(gpointer key, gpointer value, gpointer user_data)
{
    Block *block = value;
    qemu_plugin_scoreboard_free(block->exec_count);
}

static gint cmp_dynamic_insncount(gconstpointer a, gconstpointer b)
{
    Block *ea = (Block *) a;
    Block *eb = (Block *) b;

    uint64_t count_a =
        qemu_plugin_u64_sum (qemu_plugin_scoreboard_u64 (ea->exec_count));
    uint64_t count_b =
        qemu_plugin_u64_sum (qemu_plugin_scoreboard_u64 (eb->exec_count));

    if (count_a * ea->n_insns == count_b * eb->n_insns)
      {
        if (ea->start_addr == eb->start_addr)
          return 0;
        return (ea->start_addr <= eb->start_addr) ? -1 : 1;
      }
    return (count_a * ea->n_insns) > (count_b * eb->n_insns) ? -1 : 1;
}

static gint cmp_start_addr(gconstpointer a, gconstpointer b)
{
    Block *ea = (Block *) a;
    Block *eb = (Block *) b;
    if (ea->start_addr == eb->start_addr)
      return 0;
    return (ea->start_addr < eb->start_addr) ? -1 : 1;
}

static gint cmp_dynamic_insncount_fun(gconstpointer a, gconstpointer b)
{
    FunctionCount *ea = (FunctionCount *) a;
    FunctionCount *eb = (FunctionCount *) b;
    if (ea->dyn_insn_count == eb->dyn_insn_count)
      {
        if (ea->symbol && eb->symbol)
          return strcmp (ea->symbol, eb->symbol);
        return 0;
      }
    return (ea->dyn_insn_count > eb->dyn_insn_count) ? -1 : 1;
}

static gint cmp_dynamic_execcount(gconstpointer a, gconstpointer b)
{
    Block *ea = (Block *) a;
    Block *eb = (Block *) b;
    uint64_t count_a =
        qemu_plugin_u64_sum (qemu_plugin_scoreboard_u64 (ea->exec_count));
    uint64_t count_b =
        qemu_plugin_u64_sum (qemu_plugin_scoreboard_u64 (eb->exec_count));
    if (count_a == count_b)
      {
        if (ea->start_addr == eb->start_addr)
          return 0;
        return (ea->start_addr < eb->start_addr) ? -1 : 1;
      }
    return (count_a > count_b) ? -1 : 1;
}

static gint cmp_dynamic_insn_count(gconstpointer a, gconstpointer b)
{
    InsnCount *ea = (InsnCount *) a;
    InsnCount *eb = (InsnCount *) b;
    if (ea->count == eb->count)
      return 0;
    return (ea->count > eb->count) ? -1 : 1;
}

static uint64_t string_hash(const char *str, int n) {
    unsigned long hash = 5381;

    for (int i = 0; i < n; i++) {
        hash = ((hash << 5) + hash) + str[i]; /* hash * 33 + c */
      }

    return hash;
}

static void vcpu_tb_print(unsigned int cpu_index, void *udata) {
    g_mutex_lock(&lock);
    fprintf(outfile, "0x%016"PRIx64" \n", ((Block *) udata)->start_addr);
    g_mutex_unlock(&lock);
}

/*
 *
 */
static void vcpu_tb_trans(struct qemu_plugin_tb *tb, void *userdata)
{
    /* code may be self-modifying */
    /* 1. lookup if the start_addr is already known */
    /* 2. compare if the num_insn is the same */
    /* 3. create a new block, if insns have changed */

    Block *block;
    uint64_t pc = qemu_plugin_tb_vaddr(tb);
    size_t ninsns = qemu_plugin_tb_n_insns(tb);
    uint64_t hash = pc ^ (ninsns << 48);

    g_mutex_lock(&lock);
    block = (Block *) g_hash_table_lookup(blocks, (gconstpointer) hash);

    if (block) {
        block->trans_count++;

        /* TODO: handle adding a new cnt and new insns */
    } else {
        block = g_new0(Block, 1);
        block->start_addr = pc;
        block->exec_count = qemu_plugin_scoreboard_new (sizeof (uint64_t));
        block->trans_count = 1;
        block->n_insns = ninsns;
        block->next = NULL;
        block->insns = malloc(sizeof(Insn) * ninsns);
        block->symbol = qemu_plugin_insn_symbol(qemu_plugin_tb_get_insn(tb, 0));

        unsigned long off = 0;
        for (int i = 0; i < ninsns; i++) {
            struct qemu_plugin_insn *insn = qemu_plugin_tb_get_insn(tb, i);

            block->insns[i].len = qemu_plugin_insn_size(insn);
            qemu_plugin_insn_data(insn, &(block->insns[i].data), block->insns[i].len);

            block->insns[i].disasm = qemu_plugin_insn_disas(insn);
            block->insns[i].addr = pc + off;
            off += block->insns[i].len;
        }

        g_hash_table_insert(blocks, (gpointer) hash, (gpointer) block);
    }

    g_mutex_unlock(&lock);

    qemu_plugin_register_vcpu_tb_exec_inline_per_vcpu
      (tb, QEMU_PLUGIN_INLINE_ADD_U64,
       qemu_plugin_scoreboard_u64 (block->exec_count), 1);

    if (record_bb_trace) {
      qemu_plugin_register_vcpu_tb_exec_cb(tb, vcpu_tb_print,
                                           QEMU_PLUGIN_CB_NO_REGS,
                                           (void *)(block));
    }
}

/* Hacky way to check if an insn is a branch i.e. one that ends a basic block.
   Currently qemu emits a # 0x1235 (branch target) when disassembling direct
   branches so finding a '#' is sufficient.  But only if the insn is not
   'auipc' which will also have a # 0x01235 comment.  */
static bool
is_branch (Insn *insn)
{
  const char *istr = insn->disasm;
  return (strstr (istr, " # 0x") != NULL && strstr (istr, "auipc") == NULL)
    || strstr (istr, " ret ") != NULL
    || strstr (istr, " jr ") != NULL
    || strstr (istr, " ecall ") != NULL
    || strstr (istr, " jalr ") != NULL;
}

static bool
crosses_page_boundary (uint64_t first, uint64_t second)
{
  return first % 4096 > second % 4096;
}

static bool
ends_block (Insn *insn)
{
  uint64_t cur = insn->addr;
  uint64_t next = insn->addr + insn->len;
  return (crosses_page_boundary (cur, next) && !is_branch (insn));
}

static void plugin_exit(void *p)
{
    /*
     * Create a dump file and a summary file.
     * The summary contains:
     *   Dynamic instruction count
     *   50 hottest blocks by number of instructions executed
     *   statistics on the plugin
     */
    GList *counts, *it;
    int i;

    g_mutex_lock(&lock);
    fprintf(outfile, "collected %d translation blocks\n",
            g_hash_table_size(blocks));
    counts = g_hash_table_get_values(blocks);

    /* Create a skip list.  */
    GHashTable *skipped = g_hash_table_new (NULL, g_direct_equal);
    Block *last_unfinished_block = NULL;

    /* First, fix up blocks that were split due to a page boundary.  */
    it = g_list_sort(counts, cmp_start_addr);

    if (it) {
        for (GList *e = it; e;  e = e->next) {
            Block *block = (Block *) e->data;

            if (last_unfinished_block)
              {
                /* If we have a previous unfinished block copy this block's
                   insns to it and correct the number of insns.  Add this block
                   to the skip list.  */
                size_t n_combined_insns = last_unfinished_block->n_insns + block->n_insns;
                Insn *tmpinsns = malloc (sizeof (Insn) * n_combined_insns);

                for (i = 0; i < last_unfinished_block->n_insns; i++)
                  tmpinsns[i] = last_unfinished_block->insns[i];

                for (i = last_unfinished_block->n_insns; i < n_combined_insns; i++)
                  tmpinsns[i] = block->insns[i - last_unfinished_block->n_insns];

                free (last_unfinished_block->insns);
                last_unfinished_block->insns = tmpinsns;
                last_unfinished_block->n_insns = n_combined_insns;

                uint64_t hash = block->start_addr ^ (block->n_insns << 48);
                g_hash_table_insert (skipped, (gpointer) hash, (gpointer) 1);
              }

            Insn last_insn = block->insns[block->n_insns - 1];
            if (ends_block (&last_insn)) {
                /* If so remember this block as the last unfinished block.  But
                   only if the previous block wasn't unfinished itself.  */
                if (!last_unfinished_block)
                  last_unfinished_block = block;
            } else
              last_unfinished_block = NULL;
        }
    }

    fprintf(outfile, "## Blocks (by dynamic instructions)\n\n");
    /* Hot-blocks, by executed instructions */
    counts = g_hash_table_get_values(blocks);
    it = g_list_sort(counts, cmp_dynamic_insncount);

    uint64_t total_insns_executed = 0;
    uint64_t total_blocks_executed = 0;

    GHashTable *insns = g_hash_table_new(NULL, g_direct_equal);
    GHashTable *functions = g_hash_table_new(NULL, g_direct_equal);

    if (it) {
        for (GList *e = it; e;  e = e->next) {
            Block *block = (Block *) e->data;

            uint64_t hash = block->start_addr ^ (block->n_insns << 48);
            if (g_hash_table_lookup (skipped, (gconstpointer) hash))
                continue;

            uint64_t block_exec_count = qemu_plugin_u64_sum
              (qemu_plugin_scoreboard_u64 (block->exec_count));
            total_insns_executed += block->n_insns * block_exec_count;
            total_blocks_executed += block_exec_count;

            /* Go over all instructions of the block and count each insn
               individually.  */
            for (i = 0; i < block->n_insns; i++) {
                char mnem[MNEMONIC_SZ];
                strncpy (mnem, block->insns[i].disasm + 0, MNEMONIC_SZ - 1);

                hash = string_hash (mnem, MNEMONIC_SZ - 1);

                InsnCount *insn_count = (InsnCount *) g_hash_table_lookup(insns, (gconstpointer) hash);
                if (!insn_count) {
                    insn_count = g_new0(InsnCount, 1);
                    insn_count->count = block_exec_count;
                    strncpy (insn_count->mnemonic, block->insns[i].disasm + 0, MNEMONIC_SZ - 1);

                    g_hash_table_insert(insns, (gpointer) hash, (gpointer) insn_count);
                } else {
                    insn_count->count += block_exec_count;
                }
            }

            /* Match blocks and functions.  Then set the number of
               function-associated dynamic instructions.  */
            FunctionCount *fun;
            fun = (FunctionCount *) g_hash_table_lookup(functions, (gconstpointer) block->symbol);
            if (!fun) {
                fun = g_new0(FunctionCount, 1);
                fun->dyn_insn_count = block->n_insns * block_exec_count;
                fun->symbol = block->symbol;

                g_hash_table_insert(functions, (gpointer) block->symbol, (gpointer) fun);
            } else {
                fun->dyn_insn_count += block->n_insns * block_exec_count;
            }
        }

        /* Print block properties and insns.  */
        for (GList *e = it; e; e = e->next) {
            Block *block = (Block *) e->data;

            uint64_t hash = block->start_addr ^ (block->n_insns << 48);
            if (g_hash_table_lookup (skipped, (gconstpointer) hash))
                continue;

            uint64_t block_exec_count = qemu_plugin_u64_sum
              (qemu_plugin_scoreboard_u64 (block->exec_count));

            uint64_t n_insns_executed = block->n_insns * block_exec_count;
            fprintf(outfile, "  0x%016"PRIx64" %13"PRId64" %7.4lf%% %s\n",
                    block->start_addr,
                    n_insns_executed,
                    ((double)n_insns_executed * 100)/total_insns_executed,
                    block->symbol ? block->symbol : "");

            for (i = 0; i < block->n_insns; ++i) {
                fprintf(outfile, "      %s\n", block->insns[i].disasm);

            }
        }

        g_list_free(it);
    }

    /* Hot-blocks, by block executions */
    fprintf(outfile, "\n## Blocks (by dynamic invocations)\n\n");

    counts = g_hash_table_get_values(blocks);
    it = g_list_sort(counts, cmp_dynamic_execcount);
    if (it) {
        for (GList *e = it; e; e = e->next) {
            Block *block = (Block *) e->data;

            uint64_t hash = block->start_addr ^ (block->n_insns << 48);
            if (g_hash_table_lookup (skipped, (gconstpointer) hash))
                continue;

            uint64_t block_exec_count = qemu_plugin_u64_sum
              (qemu_plugin_scoreboard_u64 (block->exec_count));

            fprintf(outfile, "  0x%016"PRIx64" %13"PRId64" %7.4lf%% %s\n",
                    block->start_addr,
                    block_exec_count,
                    ((double)block_exec_count * 100) / total_blocks_executed,
                    block->symbol ? block->symbol : "");
        }

        g_list_free(it);
    }

    /* Hot functions, by executed instructions executions */
    fprintf(outfile, "\n## Functions (by dynamic instructions)\n\n");

    counts = g_hash_table_get_values(functions);
    it = g_list_sort(counts, cmp_dynamic_insncount_fun);

    if (it) {
        for (GList *e = it; e; e = e->next) {
            FunctionCount *rec = (FunctionCount *) e->data;
            uint64_t n_insns_executed = rec->dyn_insn_count;
            fprintf(outfile,
                    "  %13"PRId64" %7.4lf%% %s\n",
                    n_insns_executed,
                    ((double)n_insns_executed * 100) / total_insns_executed,
                    rec->symbol ? rec->symbol : "");
        }

        g_list_free(it);
    }

    /* Hot insns, by execution count.  */
    fprintf(outfile, "\n## Instructions (by dynamic count)\n\n");

    counts = g_hash_table_get_values(insns);
    it = g_list_sort(counts, cmp_dynamic_insn_count);

    if (it) {
        for (GList *e = it; e; e = e->next) {
            InsnCount *rec = (InsnCount *) e->data;
            fprintf(outfile, "  %13"PRId64" %7.4lf%% %s\n",
                    rec->count,
                    ((double)rec->count * 100) / total_insns_executed,
                    g_strstrip (rec->mnemonic));
        }

        g_list_free(it);
    }

    fprintf(outfile, "\n## Summary\n\n");
    fprintf(outfile, "  Dynamic instruction count:   %"PRId64"\n",
                           total_insns_executed);
    fprintf(outfile, "  Translation blocks executed: %d\n",
                           g_hash_table_size(blocks));
    fprintf(outfile, "  Functions executed: %d\n",
                           g_hash_table_size(functions));
    g_mutex_unlock(&lock);
    fflush(outfile);

    g_hash_table_foreach (blocks, exec_count_free, NULL);
    g_hash_table_destroy (blocks);
}

static void plugin_init(void)
{
    blocks = g_hash_table_new(NULL, g_direct_equal);
}

#define BUFSZ (2 * PATH_MAX)
#define BUFSZ_PAD (2 * PATH_MAX - 100 - NAME_MAX)

QEMU_PLUGIN_EXPORT
int qemu_plugin_install(qemu_plugin_id_t id, const qemu_info_t *info,
                        int argc, char **argv)
{
    char* out_file_name = NULL;
    char  tmp[BUFSZ];

    char  current_dir[BUFSZ_PAD];
    char *res = getcwd(current_dir, BUFSZ_PAD);
    if (!res) {
        fprintf(stderr, "could not get current directory\n");
        return -1;
      }

    unsigned pid = getpid();

    // Default output file name if nothing is specified.
    snprintf(tmp, BUFSZ, "%s/%d.collect", current_dir, pid);

    for (int i = 0; i < argc; i++) {
        char *opt = argv[i];

        if (g_str_has_prefix(opt, "collect-out=")) {
            snprintf(tmp, BUFSZ, "%s-%d.collect", opt + 12, pid);
        }
        else if (g_str_has_prefix(opt, "exec-args=")) {
            char exec_args_str[PATH_MAX];
            char exec_args[NAME_MAX - 20];

            strcpy(exec_args_str, opt + 10);

            // if the filename is too long, just use "pid-filename_too_long.collect".
            if (strlen(exec_args_str) > NAME_MAX - 20) {
              strcpy(exec_args_str, "filename_too_long");
            }
            strcpy(exec_args, exec_args_str);

            snprintf(tmp, BUFSZ, "%s/%d-%s.collect", current_dir, pid, exec_args);
        }
        else if (g_str_equal(opt, "record-bb-trace=true")) {
            record_bb_trace = 1;
        }
        else {
            fprintf(stderr, "option parsing failed: %s\n", opt);
            return -1;
        }
    }

    out_file_name = tmp;

    outfile = fopen(out_file_name, "w");
    if (outfile == NULL) {
      fprintf(stderr, "Couldn't open file %s for writing!\n", out_file_name);
      return -1;
    }

    /*
      - output file
      - ???

    if (argc && strcmp(argv[0], "inline") == 0) {
        do_inline = true;
    }
    */

    plugin_init();

    qemu_plugin_register_vcpu_tb_trans_cb(id, vcpu_tb_trans, NULL);
    qemu_plugin_register_atexit_cb(id, plugin_exit, NULL);
    return 0;
}
