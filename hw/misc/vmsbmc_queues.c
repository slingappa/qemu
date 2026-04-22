#include "qemu/osdep.h"
#include "vmsbmc_init.h"
#include "qemu/thread.h"

static inline QemuMutex *vmsbmc_queue_lock(struct vmsbmc_queue *queue)
{
    return (QemuMutex *)queue->lock;
}

/*
 * function to create a queue of given capacity. It initializes size of
 * queue as 0
 */
struct vmsbmc_queue *vmsbmc_create_queue(unsigned qid, unsigned capacity,
                                         unsigned item_sz)
{
     struct vmsbmc_queue *queue = (struct vmsbmc_queue *)vmsbmc_env_zalloc(
                                        sizeof(struct vmsbmc_queue));

    if (!queue || !capacity || !item_sz) {
        return NULL;
    }

    queue->capacity = capacity;
    queue->item_sz = item_sz;
    queue->front = queue->size = 0;

    queue->rear = capacity - 1;
    queue->array = (void *)vmsbmc_env_zalloc(
                                        queue->capacity * queue->item_sz);
    if (!queue->array) {
        vmsbmc_env_free(queue);
        return NULL;
    }

    queue->lock = vmsbmc_env_zalloc(sizeof(QemuMutex));
    if (!queue->lock) {
        vmsbmc_env_free(queue->array);
        vmsbmc_env_free(queue);
        return NULL;
    }

    qemu_mutex_init(vmsbmc_queue_lock(queue));
    queue->qid = qid;

    return queue;
}

static void *get_elem(struct vmsbmc_queue *queue, int idx)
{
    return (char *)queue->array + (idx * queue->item_sz);
}

static int vmsbmc_queue_isfull_locked(struct vmsbmc_queue *queue)
{
    return (queue->size == queue->capacity);
}

static int vmsbmc_queue_isempty_locked(struct vmsbmc_queue *queue)
{
    return (queue->size == 0);
}

/*
 * vmsbmc_queue is full when size becomes
 * equal to the capacity
 */
int vmsbmc_queue_isfull(struct vmsbmc_queue *queue)
{
    int full;

    if (!queue) {
        return 0;
    }

    qemu_mutex_lock(vmsbmc_queue_lock(queue));
    full = vmsbmc_queue_isfull_locked(queue);
    qemu_mutex_unlock(vmsbmc_queue_lock(queue));

    return full;
}

/* vmsbmc_queue is empty when size is 0 */
int vmsbmc_queue_isempty(struct vmsbmc_queue *queue)
{
    int empty;

    if (!queue) {
        return 1;
    }

    qemu_mutex_lock(vmsbmc_queue_lock(queue));
    empty = vmsbmc_queue_isempty_locked(queue);
    qemu_mutex_unlock(vmsbmc_queue_lock(queue));

    return empty;
}

/*
 * Function to add an item to the queue.
 * It changes rear and size
 */
static int vmsbmc_queue_enqueue_internal(struct vmsbmc_queue *queue,
                                         void *item,
                                         int items,
                                         vmsbmc_bool_t drop_oldest_on_full)
{
    char *item_ptr = item;

    if (!queue || !item || items <= 0) {
        return -1;
    }

    qemu_mutex_lock(vmsbmc_queue_lock(queue));

    do {
        if (vmsbmc_queue_isfull_locked(queue)) {
            if (!drop_oldest_on_full) {
                qemu_mutex_unlock(vmsbmc_queue_lock(queue));
                return -1;
            }

            queue->front = (queue->front + 1) % queue->capacity;
            queue->size = queue->size - 1;
        }

        queue->rear = (queue->rear + 1)
            % queue->capacity;

        vmsbmc_env_memcpy(get_elem(queue, queue->rear), item_ptr,
                          queue->item_sz);
        queue->size = queue->size + 1;

        item_ptr += queue->item_sz;
        items--;
    } while (items);

    qemu_mutex_unlock(vmsbmc_queue_lock(queue));

    return 0;
}

int vmsbmc_queue_enqueue(struct vmsbmc_queue *queue, void *item, int items)
{
    return vmsbmc_queue_enqueue_internal(queue, item, items, false);
}

int vmsbmc_queue_enqueue_drop_oldest(struct vmsbmc_queue *queue, void *item,
                                     int items)
{
    return vmsbmc_queue_enqueue_internal(queue, item, items, true);
}

/*
 * Function to remove an item from queue.
 * It changes front and size
 */
static void *vmsbmc_queue_dequeue_internal(struct vmsbmc_queue *queue,
                                           vmsbmc_bool_t keep_last)
{
    void *item;

    if (!queue) {
        return NULL;
    }

    qemu_mutex_lock(vmsbmc_queue_lock(queue));

    if (vmsbmc_queue_isempty_locked(queue)) {
        qemu_mutex_unlock(vmsbmc_queue_lock(queue));
        return NULL;
    }

    item = get_elem(queue, queue->front);

    if (keep_last && queue->size == 1) {
        qemu_mutex_unlock(vmsbmc_queue_lock(queue));
        return item;
    }

    queue->front = (queue->front + 1)
        % queue->capacity;

    queue->size = queue->size - 1;

    qemu_mutex_unlock(vmsbmc_queue_lock(queue));

    return item;
}

int vmsbmc_queue_dequeue_copy(struct vmsbmc_queue *queue, void *item,
                              vmsbmc_bool_t keep_last)
{
    void *elem;

    if (!queue || !item) {
        return -1;
    }

    qemu_mutex_lock(vmsbmc_queue_lock(queue));

    if (vmsbmc_queue_isempty_locked(queue)) {
        qemu_mutex_unlock(vmsbmc_queue_lock(queue));
        return -1;
    }

    elem = get_elem(queue, queue->front);
    vmsbmc_env_memcpy(item, elem, queue->item_sz);

    if (!(keep_last && queue->size == 1)) {
        queue->front = (queue->front + 1) % queue->capacity;
        queue->size = queue->size - 1;
    }

    qemu_mutex_unlock(vmsbmc_queue_lock(queue));

    return 0;
}

void *vmsbmc_queue_dequeue(struct vmsbmc_queue *queue)
{
    return vmsbmc_queue_dequeue_internal(queue, false);
}
