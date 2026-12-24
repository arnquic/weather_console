#include "data_manager.h"
#include "display_manager.h"

static float tempData[MAX_POINTS];
static float humidityData[MAX_POINTS];
static float pressureData[MAX_POINTS];
static int dataCount = 0;
static int currentIndex = 0;

static float minValue = 0;
static float maxValue = 100;
static float avgValue = 0;

void initDataBuffers() {
  for(int i = 0; i < MAX_POINTS; i++) {
    tempData[i] = 0;
    humidityData[i] = 0;
    pressureData[i] = 0;
  }
  dataCount = 0;
  currentIndex = 0;
}

void addDataPoint(float tempValue, float humidityValue, float pressureValue) {
  tempData[currentIndex] = tempValue;
  humidityData[currentIndex] = humidityValue;
  pressureData[currentIndex] = pressureValue;
  currentIndex = (currentIndex + 1) % MAX_POINTS;
  
  if(dataCount < MAX_POINTS) {
    dataCount++;
  }

  updateMinMaxForCurrentView();
  setRedrawFlag();
}

void updateHumidityData(float value) {
  int latestIdx = (currentIndex - 1 + MAX_POINTS) % MAX_POINTS;
  humidityData[latestIdx] = value;
  
  if(getCurrentView() == VIEW_HUMIDITY) {
    updateMinMaxForCurrentView();
    setRedrawFlag();
  }
}

void updatePressureData(float value) {
  int latestIdx = (currentIndex - 1 + MAX_POINTS) % MAX_POINTS;
  pressureData[latestIdx] = value;
  
  if(getCurrentView() == VIEW_PRESSURE) {
    updateMinMaxForCurrentView();
    setRedrawFlag();
  }
}

void updateMinMaxForCurrentView() {
  if(dataCount == 0) {
    return;
  }
  
  float* data;
  
  switch(getCurrentView()) {
    case VIEW_TEMP:
      data = tempData;
      break;
    case VIEW_HUMIDITY:
      data = humidityData;
      break;
    case VIEW_PRESSURE:
      data = pressureData;
      break;
  }
  
  // Min/max/average over every buffered sample, oldest first
  int pointsToCheck = dataCount;
  int startIdx = getStartIndex();
  
  minValue = data[startIdx];
  maxValue = data[startIdx];
  float sum = 0;

  for(int i = 0; i < pointsToCheck; i++) {
    int idx = (startIdx + i) % MAX_POINTS;
    if(data[idx] < minValue) minValue = data[idx];
    if(data[idx] > maxValue) maxValue = data[idx];
    sum += data[idx];
  }

  avgValue = sum / pointsToCheck;

  float range = maxValue - minValue;
  if(range < 0.1) range = 10;
  minValue -= range * 0.1;
  maxValue += range * 0.1;
}

void getMinMaxValues(float* minVal, float* maxVal) {
  *minVal = minValue;
  *maxVal = maxValue;
}

void getAverageValue(float* avg) {
  *avg = avgValue;
}

void getFullBufferAverages(float* tempAvg, float* humidityAvg, float* pressureAvg) {
  if(dataCount == 0) {
    *tempAvg = 0;
    *humidityAvg = 0;
    *pressureAvg = 0;
    return;
  }

  float tempSum = 0, humiditySum = 0, pressureSum = 0;
  for(int i = 0; i < dataCount; i++) {
    tempSum += tempData[i];
    humiditySum += humidityData[i];
    pressureSum += pressureData[i];
  }

  *tempAvg = tempSum / dataCount;
  *humidityAvg = humiditySum / dataCount;
  *pressureAvg = pressureSum / dataCount;
}

int getStartIndex() {
  // Index of the oldest buffered sample
  return (dataCount < MAX_POINTS) ? 0 : currentIndex;
}

float* getTempData() { return tempData; }
float* getHumidityData() { return humidityData; }
float* getPressureData() { return pressureData; }
int getDataCount() { return dataCount; }
int getCurrentIndex() { return currentIndex; }
int getMaxPoints() { return MAX_POINTS; }