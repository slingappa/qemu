#include "hw/misc/vmsbmc_init.h"
#include <unistd.h>

/*
 * function to create a queue of given capacity. It initializes size of
 * queue as 0
 */
struct vmsbmc_queue *vmsbmc_create_queue(unsigned qid, unsigned capacity,
                                         unsigned item_sz)
{
     struct vmsbmc_queue *queue = (struct vmsbmc_queue *)vmsbmc_env_zalloc(
                                        sizeof(struct vmsbmc_queue));

    queue->capacity = capacity;
    queue->item_sz = item_sz;
    queue->front = queue->size = 0;

    queue->rear = capacity - 1;
    queue->array = (void *)vmsbmc_env_zalloc(
                                        queue->capacity * queue->item_sz);
    queue->qid = qid;

    return queue;
}

static void *get_elem(struct vmsbmc_queue *queue, int idx)
{
    return queue->array + (idx * queue->item_sz);
}

/*
 * vmsbmc_queue is full when size becomes
 * equal to the capacity
 */
int vmsbmc_queue_isfull(struct vmsbmc_queue *queue)
{
    return (queue->size == queue->capacity);
}

/* vmsbmc_queue is empty when size is 0 */
int vmsbmc_queue_isempty(struct vmsbmc_queue *queue)
{
    return (queue->size == 0);
}

/*
 * Function to add an item to the queue.
 * It changes rear and size
 */
int vmsbmc_queue_enqueue(struct vmsbmc_queue *queue, void *item, int items)
{

    queue->lock = true;

    do {
        if (vmsbmc_queue_isfull(queue)) {
            return -1;
        }

        queue->rear = (queue->rear + 1)
            % queue->capacity;

        vmsbmc_env_memcpy(get_elem(queue, queue->rear), item, queue->item_sz);
        queue->size = queue->size + 1;

        item++;
        items--;
    } while (items);

    queue->lock = false;

    return 0;
}

/*
 * Function to remove an item from queue.
 * It changes front and size
 */
void *vmsbmc_queue_dequeue(struct vmsbmc_queue *queue)
{
    void *item;

    if (vmsbmc_queue_isempty(queue)) {
        return NULL;
    }

    /* spin for lock */
    while (queue->lock) {
        usleep(1);
    }
    queue->lock = true;

    item = get_elem(queue, queue->front);
    queue->front = (queue->front + 1)
        % queue->capacity;

    queue->size = queue->size - 1;

    queue->lock = false;

    return item;
}
