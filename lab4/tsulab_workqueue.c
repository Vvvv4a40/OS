#define pr_fmt(fmt) KBUILD_MODNAME ": " fmt

#include <linux/delay.h>
#include <linux/errno.h>
#include <linux/init.h>
#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/printk.h>
#include <linux/random.h>
#include <linux/semaphore.h>
#include <linux/workqueue.h>

#define WORK_COUNT 6
#define MAX_ACTIVE_WORKS 2

struct lab_work {
	struct work_struct work;
	unsigned int id;
	unsigned int stages;
	unsigned int delay_ms;
};

static struct lab_work lab_works[WORK_COUNT];
static struct workqueue_struct *lab_queue;
static struct semaphore work_slots;

static void lab_work_handler(struct work_struct *work)
{
	struct lab_work *item = container_of(work, struct lab_work, work);
	unsigned int stage;

	/* An unbound workqueue may enforce max_active separately on each NUMA node. */
	down(&work_slots);
	for (stage = 1; stage <= item->stages; ++stage) {
		pr_info("work %u: stage %u/%u (%u ms)\n",
			item->id, stage, item->stages, item->delay_ms);
		msleep(item->delay_ms);
	}
	pr_info("work %u finished\n", item->id);
	up(&work_slots);
}

static int __init tsulab_workqueue_init(void)
{
	unsigned int i;

	sema_init(&work_slots, MAX_ACTIVE_WORKS);
	lab_queue = alloc_workqueue("tsulab_queue", WQ_UNBOUND, MAX_ACTIVE_WORKS);
	if (!lab_queue)
		return -ENOMEM;

	for (i = 0; i < ARRAY_SIZE(lab_works); ++i) {
		struct lab_work *item = &lab_works[i];

		item->id = i + 1;
		item->stages = get_random_u32_inclusive(2, 4);
		item->delay_ms = get_random_u32_inclusive(1000, 1500);
		INIT_WORK(&item->work, lab_work_handler);
		if (!queue_work(lab_queue, &item->work)) {
			pr_err("could not queue work %u\n", item->id);
			destroy_workqueue(lab_queue);
			return -EIO;
		}
	}

	pr_info("queued %zu works, up to %d active\n", ARRAY_SIZE(lab_works),
		MAX_ACTIVE_WORKS);
	return 0;
}

static void __exit tsulab_workqueue_exit(void)
{
	flush_workqueue(lab_queue);
	destroy_workqueue(lab_queue);
	pr_info("unloaded: all %zu works completed\n", ARRAY_SIZE(lab_works));
}

module_init(tsulab_workqueue_init);
module_exit(tsulab_workqueue_exit);

MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Long-running jobs in a private workqueue");
