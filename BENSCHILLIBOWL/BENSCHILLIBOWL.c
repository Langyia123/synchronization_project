
#include "BENSCHILLIBOWL.h"

#include <assert.h>
#include <stdlib.h>
#include <time.h>

bool IsEmpty(BENSCHILLIBOWL* bcb);
bool IsFull(BENSCHILLIBOWL* bcb);
void AddOrderToBack(Order **orders, Order *order);

MenuItem BENSCHILLIBOWLMenu[] = {
    "BensChilli",
    "BensHalfSmoke",
    "BensHotDog",
    "BensChilliCheeseFries",
    "BensShake",
    "BensHotCakes",
    "BensCake",
    "BensHamburger",
    "BensVeggieBurger",
    "BensOnionRings",
};

int BENSCHILLIBOWLMenuLength = 10;

// Protect random menu selection between customer threads.
static pthread_mutex_t menu_mutex =
    PTHREAD_MUTEX_INITIALIZER;

/**
 * Select a random item from the menu.
 */
MenuItem PickRandomMenuItem() {

    pthread_mutex_lock(&menu_mutex);

    int index = rand() % BENSCHILLIBOWLMenuLength;
    MenuItem item = BENSCHILLIBOWLMenu[index];

    pthread_mutex_unlock(&menu_mutex);

    return item;
}

/**
 * Allocate and initialize the restaurant.
 */
BENSCHILLIBOWL* OpenRestaurant(
    int max_size,
    int expected_num_orders
) {
    if (max_size <= 0 || expected_num_orders < 0) {
        return NULL;
    }

    BENSCHILLIBOWL *bcb =
        malloc(sizeof(BENSCHILLIBOWL));

    if (bcb == NULL) {
        return NULL;
    }

    // Initialize the restaurant variables.
    bcb->orders = NULL;
    bcb->current_size = 0;
    bcb->max_size = max_size;
    bcb->next_order_number = 1;
    bcb->orders_handled = 0;
    bcb->expected_num_orders = expected_num_orders;

    // Initialize the mutex.
    if (pthread_mutex_init(&bcb->mutex, NULL) != 0) {
        free(bcb);
        return NULL;
    }

    // Initialize the condition for adding orders.
    if (pthread_cond_init(
            &bcb->can_add_orders, NULL) != 0) {
        pthread_mutex_destroy(&bcb->mutex);
        free(bcb);
        return NULL;
    }

    // Initialize the condition for getting orders.
    if (pthread_cond_init(
            &bcb->can_get_orders, NULL) != 0) {
        pthread_cond_destroy(&bcb->can_add_orders);
        pthread_mutex_destroy(&bcb->mutex);
        free(bcb);
        return NULL;
    }

    printf("Restaurant is open!\n");

    return bcb;
}

/**
 * Close the restaurant and release its resources.
 */
void CloseRestaurant(BENSCHILLIBOWL* bcb) {

    if (bcb == NULL) {
        return;
    }

    pthread_mutex_lock(&bcb->mutex);

    // Verify that all orders have been handled.
    assert(bcb->current_size == 0);
    assert(bcb->orders == NULL);

    assert(bcb->orders_handled ==
           bcb->expected_num_orders);

    assert(bcb->orders_handled ==
           bcb->next_order_number - 1);

    printf("Total orders received: %d\n",
           bcb->next_order_number - 1);

    printf("Total orders fulfilled: %d\n",
           bcb->orders_handled);

    pthread_mutex_unlock(&bcb->mutex);

    // Destroy synchronization objects.
    pthread_cond_destroy(&bcb->can_add_orders);
    pthread_cond_destroy(&bcb->can_get_orders);
    pthread_mutex_destroy(&bcb->mutex);

    // Free the restaurant.
    free(bcb);

    printf("Restaurant is closed!\n");
}

/**
 * Add an order to the back of the queue.
 */
int AddOrder(BENSCHILLIBOWL* bcb, Order* order) {

    if (bcb == NULL || order == NULL) {
        return -1;
    }

    pthread_mutex_lock(&bcb->mutex);

    // Wait while the restaurant is full.
    while (IsFull(bcb) &&
           bcb->next_order_number - 1 <
           bcb->expected_num_orders) {

        pthread_cond_wait(
            &bcb->can_add_orders,
            &bcb->mutex
        );
    }

    // Do not accept more orders than expected.
    if (bcb->next_order_number - 1 >=
        bcb->expected_num_orders) {

        pthread_mutex_unlock(&bcb->mutex);
        return -1;
    }

    // Assign a unique order number.
    order->order_number = bcb->next_order_number;
    bcb->next_order_number++;

    // Add the order to the back of the queue.
    AddOrderToBack(&bcb->orders, order);

    bcb->current_size++;

    // Save the number before releasing the mutex.
    int order_number = order->order_number;

    // Notify a waiting cook.
    pthread_cond_signal(&bcb->can_get_orders);

    // Wake any producers waiting after the last order.
    if (bcb->next_order_number - 1 ==
        bcb->expected_num_orders) {
        pthread_cond_broadcast(&bcb->can_add_orders);
    }

    pthread_mutex_unlock(&bcb->mutex);

    return order_number;
}

/**
 * Remove an order from the front of the queue.
 */
Order *GetOrder(BENSCHILLIBOWL* bcb) {

    if (bcb == NULL) {
        return NULL;
    }

    pthread_mutex_lock(&bcb->mutex);

    // Wait while the queue is empty and more
    // orders are expected.
    while (IsEmpty(bcb) &&
           bcb->orders_handled <
           bcb->expected_num_orders) {

        pthread_cond_wait(
            &bcb->can_get_orders,
            &bcb->mutex
        );
    }

    // All expected orders have been handled.
    if (IsEmpty(bcb) &&
        bcb->orders_handled >=
        bcb->expected_num_orders) {

        pthread_cond_broadcast(&bcb->can_get_orders);

        pthread_mutex_unlock(&bcb->mutex);

        return NULL;
    }

    // Remove the first order from the queue.
    Order *order = bcb->orders;

    bcb->orders = order->next;
    order->next = NULL;

    bcb->current_size--;
    bcb->orders_handled++;

    // Notify a waiting customer that space is available.
    pthread_cond_signal(&bcb->can_add_orders);

    // Notify all cooks when the last order is handled.
    if (bcb->orders_handled ==
        bcb->expected_num_orders) {

        pthread_cond_broadcast(&bcb->can_get_orders);
    }

    pthread_mutex_unlock(&bcb->mutex);

    return order;
}

/**
 * Check whether the restaurant queue is empty.
 * Called while holding the restaurant mutex.
 */
bool IsEmpty(BENSCHILLIBOWL* bcb) {
    return bcb->current_size == 0;
}

/**
 * Check whether the restaurant queue is full.
 * Called while holding the restaurant mutex.
 */
bool IsFull(BENSCHILLIBOWL* bcb) {
    return bcb->current_size >= bcb->max_size;
}

/**
 * Add an order to the rear of the linked-list queue.
 * Called while holding the restaurant mutex.
 */
void AddOrderToBack(Order **orders, Order *order) {

    order->next = NULL;

    // If the queue is empty, this becomes the first order.
    if (*orders == NULL) {
        *orders = order;
        return;
    }

    // Traverse to the end of the queue.
    Order *current = *orders;

    while (current->next != NULL) {
        current = current->next;
    }

    // Append the new order.
    current->next = order;
}
