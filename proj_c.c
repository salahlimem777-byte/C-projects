#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* --- CONSTANTS --- */
#define CONFIG_FILE "config.txt"
#define LOG_FILE "log.txt"
#define REPORT_FILE "rapport_journalier.txt"

#define DEFAULT_MIN 18.0
#define DEFAULT_MAX 25.0
#define DEFAULT_INTERVAL 2

/* Alert levels */
#define ALERT_NONE 0
#define ALERT_WARNING 1
#define ALERT_MODERATE 2
#define ALERT_CRITICAL 3

/* --- STRUCTURES --- */
/* Structure to hold configuration values */
typedef struct {
    float seuil_min;
    float seuil_max;
    int intervalle_mesure;
} Configuration;

/* Structure to hold daily statistics */
typedef struct {
    float temp_min;
    float temp_max;
    float temp_sum;
    int count;
    int alerts_level1;
    int alerts_level2;
    int alerts_level3;
    int alert_duration; /* Total time spent in alert state */
} Statistics;


/* --- FUNCTION PROTOTYPES --- */
void get_current_time(char *buffer);
void load_configuration(Configuration *config);
float read_temperature(int manual_mode, float manual_temp);
int determine_alert_level(float temp, Configuration config);
void process_temperature(float temp, Configuration config, Statistics *stats, int *consecutive_abnormal);
void log_event(float temp, const char *message);
int generate_report(Statistics stats);
void init_statistics(Statistics *stats);
void clear_input_buffer(void);


/* --- MAIN FUNCTION --- */
int main() {
    Configuration config;
    Statistics stats;
    int consecutive_abnormal = 0;
    int choice = 0;
    float manual_temp;

    /* Initialize random number generator using the current time */
    srand(time(NULL));

    /* Load config and initialize stats */
    load_configuration(&config);
    init_statistics(&stats);

    printf("=== Smart Temperature Controller ===\n");
    printf("Configuration loaded: Min=%.2f, Max=%.2f, Interval=%d\n", 
           config.seuil_min, config.seuil_max, config.intervalle_mesure);

    /* Interactive Menu (Extra Task Feature) */
    do {
        printf("\n--- MAIN MENU ---\n");
        printf("1. Simulate random temperature reading\n");
        printf("2. Enter manual temperature (for testing)\n");
        printf("3. Generate daily report\n");
        printf("4. Exit\n");
        printf("Enter your choice: ");
        
        /* Basic error handling for user input: on a non-number, discard the
           rest of the line and show the menu again instead of exiting */
        if (scanf("%d", &choice) != 1) {
            if (feof(stdin)) {
                /* No more input at all (end of file): stop cleanly */
                printf("\nNo more input. Exiting.\n");
                break;
            }
            printf("Invalid input. Please enter a number between 1 and 4.\n");
            clear_input_buffer();
            choice = 0; /* Not 4, so the loop continues */
            continue;
        }

        switch (choice) {
            case 1:
                /* Task 2: Random sensor simulation */
                {
                    float temp = read_temperature(0, 0.0);
                    process_temperature(temp, config, &stats, &consecutive_abnormal);
                }
                break;
            case 2:
                /* Task 2: Manual sensor input for testing */
                printf("Enter temperature: ");
                if (scanf("%f", &manual_temp) != 1) {
                    /* Reject the input so no fake reading enters the stats or the log */
                    printf("Invalid temperature. Reading ignored.\n");
                    clear_input_buffer();
                    break;
                }
                {
                    float temp = read_temperature(1, manual_temp);
                    process_temperature(temp, config, &stats, &consecutive_abnormal);
                }
                break;
            case 3:
                /* Task 6: Reports */
                if (generate_report(stats)) {
                    printf("Daily report generated in %s\n", REPORT_FILE);
                }
                break;
            case 4:
                printf("Exiting program. Goodbye!\n");
                break;
            default:
                printf("Invalid choice. Please try again.\n");
        }
    } while (choice != 4);

    return 0;
}


/* --- FUNCTION IMPLEMENTATIONS --- */

/* 
 * Helper function to get the current time as a formatted string.
 * This is used for logs and reports.
 */
void get_current_time(char *buffer) {
    time_t rawtime;
    struct tm *timeinfo;
    time(&rawtime);
    timeinfo = localtime(&rawtime);
    /* Format: YYYY-MM-DD HH:MM:SS */
    strftime(buffer, 20, "%Y-%m-%d %H:%M:%S", timeinfo);
}

/* 
 * Initializes the statistics structure with starting values.
 */
void init_statistics(Statistics *stats) {
    stats->temp_min = 1000.0; /* Start with a very high fake minimum */
    stats->temp_max = -1000.0; /* Start with a very low fake maximum */
    stats->temp_sum = 0.0;
    stats->count = 0;
    stats->alerts_level1 = 0;
    stats->alerts_level2 = 0;
    stats->alerts_level3 = 0;
    stats->alert_duration = 0;
}

/* 
 * Task 1: Reads configuration from config.txt. 
 * If the file doesn't exist, it creates it with default values.
 */
void load_configuration(Configuration *config) {
    FILE *file = fopen(CONFIG_FILE, "r");
    
    if (file == NULL) {
        /* File does not exist, create it with defaults */
        printf("Notice: config.txt not found. Creating default configuration.\n");
        file = fopen(CONFIG_FILE, "w");
        if (file != NULL) {
            fprintf(file, "seuil_min=%.2f\n", DEFAULT_MIN);
            fprintf(file, "seuil_max=%.2f\n", DEFAULT_MAX);
            fprintf(file, "intervalle_mesure=%d\n", DEFAULT_INTERVAL);
            fclose(file);
        } else {
            printf("Error: Could not create config.txt!\n");
        }
        config->seuil_min = DEFAULT_MIN;
        config->seuil_max = DEFAULT_MAX;
        config->intervalle_mesure = DEFAULT_INTERVAL;
    } else {
        /* Read existing file. fscanf returns the number of values it read,
           so each call must return 1; the leading space skips any whitespace
           or newline left before the key. */
        int ok = fscanf(file, " seuil_min=%f", &config->seuil_min) == 1
              && fscanf(file, " seuil_max=%f", &config->seuil_max) == 1
              && fscanf(file, " intervalle_mesure=%d", &config->intervalle_mesure) == 1;
        fclose(file);

        /* Reject an unreadable or inconsistent file instead of running with
           garbage or impossible thresholds */
        if (!ok || config->seuil_min >= config->seuil_max || config->intervalle_mesure <= 0) {
            printf("Warning: config.txt is invalid (expected seuil_min < seuil_max and "
                   "intervalle_mesure > 0). Using default values.\n");
            config->seuil_min = DEFAULT_MIN;
            config->seuil_max = DEFAULT_MAX;
            config->intervalle_mesure = DEFAULT_INTERVAL;
        }
    }
}

/*
 * Discards every character left on the current input line, so a rejected
 * entry (for example "abc") is not read again by the next scanf.
 */
void clear_input_buffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF) {
        /* discard */
    }
}

/* 
 * Task 2: Simulates a sensor. 
 * If manual_mode is 1, it returns manual_temp.
 * Otherwise, it generates a random temperature between 10.0 and 35.0.
 */
float read_temperature(int manual_mode, float manual_temp) {
    if (manual_mode == 1) {
        return manual_temp;
    } else {
        /* Generate a random float between 10.0 and 35.0 */
        return 10.0 + ((float)rand() / RAND_MAX) * 25.0;
    }
}

/* 
 * Evaluates how far the temperature is from the thresholds
 * and returns the appropriate alert level (1, 2, or 3).
 */
int determine_alert_level(float temp, Configuration config) {
    float diff = 0.0;

    if (temp >= config.seuil_min && temp <= config.seuil_max) {
        return ALERT_NONE;
    }

    if (temp < config.seuil_min) {
        diff = config.seuil_min - temp;
    } else if (temp > config.seuil_max) {
        diff = temp - config.seuil_max;
    }

    /* Logic for levels:
       diff <= 2.0         is Level 1 (Warning)
       2.0 < diff <= 5.0   is Level 2 (Moderate)
       diff > 5.0          is Level 3 (Critical) */
    if (diff <= 2.0) {
        return ALERT_WARNING;
    } else if (diff <= 5.0) {
        return ALERT_MODERATE;
    } else {
        return ALERT_CRITICAL;
    }
}

/* 
 * Task 4: Writes an event to the log file with a timestamp.
 */
void log_event(float temp, const char *message) {
    FILE *file = fopen(LOG_FILE, "a"); /* 'a' mode appends to the file */
    if (file != NULL) {
        char time_str[20];
        get_current_time(time_str);
        fprintf(file, "[%s] Temp: %.2f C - %s\n", time_str, temp, message);
        fclose(file);
    } else {
        printf("Error: Could not write to log file.\n");
    }
}

/* 
 * Task 3, 5 & Extra: Processes the reading, updates stats, manages consecutive 
 * alerts to prevent false alarms, and simulates actuators (Heater/Fan).
 */
void process_temperature(float temp, Configuration config, Statistics *stats, int *consecutive_abnormal) {
    int current_level;
    char log_message[100];

    printf("\n--- Reading: %.2f C ---\n", temp);

    /* Update min, max, and average calculations */
    stats->count++;
    stats->temp_sum += temp;
    if (temp < stats->temp_min) stats->temp_min = temp;
    if (temp > stats->temp_max) stats->temp_max = temp;

    current_level = determine_alert_level(temp, config);

    /* Check if temperature is abnormal */
    if (current_level != ALERT_NONE) {
        (*consecutive_abnormal)++; /* Increase the counter (using pointer) */
        
        /* Task 5: Only trigger alert if 3 consecutive abnormal readings occur */
        if (*consecutive_abnormal >= 3) {
            stats->alert_duration += config.intervalle_mesure;
            
            /* Update statistics based on level */
            if (current_level == ALERT_WARNING) {
                stats->alerts_level1++;
                strcpy(log_message, "WARNING: Slight deviation.");
            } else if (current_level == ALERT_MODERATE) {
                stats->alerts_level2++;
                strcpy(log_message, "MODERATE ALERT: Significant deviation.");
            } else if (current_level == ALERT_CRITICAL) {
                stats->alerts_level3++;
                strcpy(log_message, "CRITICAL ALERT: Extreme danger!");
            }

            /* Extra Task Feature: Actuator simulation */
            if (temp < config.seuil_min) {
                strcat(log_message, " Actuator triggered: HEATER ON.");
            } else {
                strcat(log_message, " Actuator triggered: FAN ON.");
            }

            /* Display and Log */
            printf(">>> %s <<<\n", log_message);
            log_event(temp, log_message);
        } else {
            /* We notice it's abnormal, but waiting for confirmation */
            printf("Status: Abnormal temp detected. Awaiting confirmation (%d/3)\n", *consecutive_abnormal);
            log_event(temp, "Abnormal reading detected (Not yet an alert)");
        }
    } else {
        /* Temperature is normal, reset the false-alarm counter */
        if (*consecutive_abnormal > 0) {
            printf("Status: Temperature returned to normal.\n");
            /* Extra Task Feature: Turn actuators off when back to normal */
            printf(">>> Actuator triggered: ALL SYSTEMS OFF. <<<\n");
            log_event(temp, "Temperature normal. Actuators turned OFF.");
        } else {
            printf("Status: Normal.\n");
            /* One log line per measurement: only log here, not after the if,
               otherwise a return to normal was written twice */
            log_event(temp, "Normal reading");
        }
        *consecutive_abnormal = 0;
    }
}

/* 
 * Task 6: Generates a daily report and saves it to a file.
 * Returns 1 on success, 0 if the file could not be opened.
 */
int generate_report(Statistics stats) {
    FILE *file = fopen(REPORT_FILE, "w"); /* 'w' overwrites the previous report */
    if (file != NULL) {
        char time_str[20];
        get_current_time(time_str);
        
        fprintf(file, "=== DAILY TEMPERATURE REPORT ===\n");
        fprintf(file, "Generated at: %s\n\n", time_str);
        
        if (stats.count > 0) {
            float average = stats.temp_sum / stats.count;
            fprintf(file, "Total Measurements: %d\n", stats.count);
            fprintf(file, "Average Temp: %.2f C\n", average);
            fprintf(file, "Minimum Temp: %.2f C\n", stats.temp_min);
            fprintf(file, "Maximum Temp: %.2f C\n", stats.temp_max);
            fprintf(file, "\n--- Alerts Summary ---\n");
            fprintf(file, "Level 1 (Warning): %d\n", stats.alerts_level1);
            fprintf(file, "Level 2 (Moderate): %d\n", stats.alerts_level2);
            fprintf(file, "Level 3 (Critical): %d\n", stats.alerts_level3);
            fprintf(file, "Total time in alert state: %d seconds\n", stats.alert_duration);
        } else {
            fprintf(file, "No data collected today.\n");
        }
        
        fclose(file);
        return 1;
    } else {
        printf("Error: Could not generate report file.\n");
        return 0;
    }
}