
#include <stdio.h>
#include <unistd.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>

#include "BENSCHILLIBOWL.h"

#define BENSCHILLIBOWL_SIZE 100
#define NUM_CUSTOMERS 90
#define NUM_COOKS 10
#define ORDERS_PER_CUSTOMER 3
#define EXPECTED_NUM_ORDERS (NUM_CUSTOMERS * ORDERS_PER_CUSTOMER)

// Global variable for the restaurant.
BENSCHILLIBOWL *bcb;

/**
 * Thread function that represents a customer.
 */
void* BENSCHILLIBOWLCustomer(void* tid) {
    int customer_id = (int)(long) tid;

    for (int i = 0; i < ORDERS_PER_CUSTOMER; i++) {

        // Allocate memory for an order.
        Order *order = malloc(sizeof(Order));

        if (order == NULL) {
            perror("Failed to allocate order");
            exit(EXIT_FAILURE);
        }

        // Populate the order.
        order->menu_item = PickRandomMenuItem();
        order->customer_id = customer_id;
        order->order_number = 0;
        order->next = NULL;

        // Add the order to the restaurant.
        if (AddOrder(bcb, order) < 0) {
            free(order);
            fprintf(stderr, "Failed to add order\n");
            exit(EXIT_FAILURE);
        }
    }

    return NULL;
}

/**
 * Thread function that represents a cook.
 */
void* BENSCHILLIBOWLCook(void* tid) {
    int cook_id = (int)(long) tid;
    int orders_fulfilled = 0;

    Order *order;

    // Continue getting orders until no more orders remain.
    while ((order = GetOrder(bcb)) != NULL) {

        printf("Cook #%d fulfilled order #%d (%s) "
               "for Customer #%d\n",
               cook_id,
               order->order_number,
               order->menu_item,
               order->customer_id);

        orders_fulfilled++;

        // Free the completed order.
        free(order);
    }

    printf("Cook #%d fulfilled %d orders\n",
           cook_id, orders_fulfilled);

    return NULL;
}

/**
 * Main function.
 */
int main(void) {

    srand((unsigned int) time(NULL));

    pthread_t customers[NUM_CUSTOMERS];
    pthread_t cooks[NUM_COOKS];

    // Open the restaurant.
    bcb = OpenRestaurant(
        BENSCHILLIBOWL_SIZE,
        EXPECTED_NUM_ORDERS
    );

    if (bcb == NULL) {
        fprintf(stderr, "Failed to open restaurant\n");
        return EXIT_FAILURE;
    }

    // Create cook threads.
    for (int i = 0; i < NUM_COOKS; i++) {
        if (pthread_create(&cooks[i], NULL,
                           BENSCHILLIBOWLCook,
                           (void*)(long) i) != 0) {
            fprintf(stderr, "Failed to create cook thread\n");
            exit(EXIT_FAILURE);
        }
    }

    // Create customer threads.
    for (int i = 0; i < NUM_CUSTOMERS; i++) {
        if (pthread_create(&customers[i], NULL,
                           BENSCHILLIBOWLCustomer,
                           (void*)(long) i) != 0) {
            fprintf(stderr, "Failed to create customer thread\n");
            exit(EXIT_FAILURE);
        }
    }

    // Wait for all customers to finish.
    for (int i = 0; i < NUM_CUSTOMERS; i++) {
        pthread_join(customers[i], NULL);
    }

    // Wait for all cooks to finish.
    for (int i = 0; i < NUM_COOKS; i++) {
        pthread_join(cooks[i], NULL);
    }

    // Close the restaurant.
    CloseRestaurant(bcb);

    bcb = NULL;

    return EXIT_SUCCESS;
}
