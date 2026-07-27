/*
 *  Weather App (simplified)
 *  -------------------------
 *  Reads an API key from .env, asks the user for a city,
 *  then prints the current weather from OpenWeatherMap.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <curl/curl.h>
#include <cjson/cJSON.h>

char response_buffer[10000];
int response_length = 0;

// Reads API_KEY=... from a .env file and copies it into key_out
int load_api_key(const char *filename, char *key_out) {
    FILE *file = fopen(filename, "r");
    if (!file) return 0;

    char line[300];
    while (fgets(line, sizeof(line), file)) {
        line[strcspn(line, "\r\n")] = '\0'; // remove newline

        if (strncmp(line, "API_KEY=", 8) == 0) {
            strcpy(key_out, line + 8); // copy everything after "API_KEY="
            fclose(file);
            return 1;
        }
    }
    fclose(file);
    return 0;
}

// curl calls this automatically whenever it receives data from the server
size_t save_response(void *data, size_t size, size_t count, void *unused) {
    int bytes = size * count;
    memcpy(response_buffer + response_length, data, bytes);
    response_length += bytes;
    response_buffer[response_length] = '\0';
    return bytes;
}

int main(void) {
    // ---- Step 1: get the API key ----
    char api_key[200];
    if (!load_api_key(".env", api_key)) {
        printf("Could not find API_KEY in .env file.\n");
        return 1;
    }

    // ---- Step 2: ask the user for a location ----
    char city[100], state[50], country[50], location[200];

    printf("City name: ");
    scanf("%s", city);

    printf("State code (- to skip): ");
    scanf("%s", state);

    printf("Country code (- to skip): ");
    scanf("%s", country);

    if (strcmp(state, "-") != 0 && strcmp(country, "-") != 0)
        sprintf(location, "%s,%s,%s", city, state, country);
    else if (strcmp(country, "-") != 0)
        sprintf(location, "%s,%s", city, country);
    else
        sprintf(location, "%s", city);

    // ---- Step 3: call the API ----
    char url[500];
    sprintf(url, "https://api.openweathermap.org/data/2.5/weather?q=%s&appid=%s&units=metric",
            location, api_key);

    printf("\nFetching weather...\n");

    CURL *curl = curl_easy_init();
    curl_easy_setopt(curl, CURLOPT_URL, url);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, save_response);
    CURLcode result = curl_easy_perform(curl);
    curl_easy_cleanup(curl);

    if (result != CURLE_OK) {
        printf("Request failed: %s\n", curl_easy_strerror(result));
        return 1;
    }

    // ---- Step 4: parse the JSON ----
    cJSON *data = cJSON_Parse(response_buffer);
    if (!data) {
        printf("Failed to parse response.\n");
        return 1;
    }

    cJSON *cod = cJSON_GetObjectItem(data, "cod");
    if (cod && cod->valueint != 200) {
        cJSON *msg = cJSON_GetObjectItem(data, "message");
        printf("API Error: %s\n", msg ? msg->valuestring : "unknown");
        cJSON_Delete(data);
        return 1;
    }

    cJSON *main_obj = cJSON_GetObjectItem(data, "main");
    cJSON *weather = cJSON_GetObjectItem(data, "weather");
    cJSON *wind_obj = cJSON_GetObjectItem(data, "wind");
    cJSON *sys_obj = cJSON_GetObjectItem(data, "sys");
    cJSON *first_weather = cJSON_GetArrayItem(weather, 0);

    char *name = cJSON_GetObjectItem(data, "name")->valuestring;
    char *country_code = cJSON_GetObjectItem(sys_obj, "country")->valuestring;
    char *desc = cJSON_GetObjectItem(first_weather, "description")->valuestring;

    double temp = cJSON_GetObjectItem(main_obj, "temp")->valuedouble;
    double feels_like = cJSON_GetObjectItem(main_obj, "feels_like")->valuedouble;
    int humidity = cJSON_GetObjectItem(main_obj, "humidity")->valueint;
    int pressure = cJSON_GetObjectItem(main_obj, "pressure")->valueint;

    double wind_speed = 0;
    if (wind_obj) {
        cJSON *speed = cJSON_GetObjectItem(wind_obj, "speed");
        if (speed) wind_speed = speed->valuedouble;
    }

    // ---- Step 5: display it nicely ----
    printf("\n----------------------------------\n");
    printf(" Weather in %s, %s\n", name, country_code);
    printf("----------------------------------\n");
    printf(" Condition   : %s\n", desc);
    printf(" Temperature : %.1f C (feels like %.1f C)\n", temp, feels_like);
    printf(" Humidity    : %d%%\n", humidity);
    printf(" Pressure    : %d hPa\n", pressure);
    printf(" Wind speed  : %.1f m/s\n", wind_speed);
    printf("----------------------------------\n\n");

    cJSON_Delete(data);
    return 0;
}