// PebbleKit JS for MARTA Rail Lines app
// 
// SECURITY NOTE: API keys are provided by users through the watch interface,
// never hardcoded in the application. Users must get their own free API key
// from http://developer.itsmarta.com/

var MARTA_API_URL = "https://developerservices.itsmarta.com:18096/itsmarta/railrealtimearrivals/developerservices/traindata";

// Cache for API responses
var cachedApiResponse = null;
var cacheTimestamp = 0;
var CACHE_DURATION = 30000; // 30 seconds cache

// Station ID to name mapping for MARTA API
function getStationNameFromId(stationId) {
  var stationMap = {
    'N01': 'North Springs',
    'N02': 'Sandy Springs', 
    'N03': 'Dunwoody',
    'N04': 'Medical Center',
    'N05': 'Buckhead',
    'N06': 'Lindbergh',
    'N07': 'Arts Center',
    'N08': 'Midtown',
    'N09': 'North Ave',
    'N10': 'Civic Center', 
    'N11': 'Peachtree Center',
    'F01': 'Five Points',
    'S01': 'Garnett',
    'S02': 'West End',
    'S03': 'Oakland City',
    'S04': 'Lakewood',
    'S05': 'East Point',
    'S06': 'College Park',
    'S07': 'Airport',
    'W01': 'Hamilton E Holmes',
    'W02': 'West Lake',
    'W03': 'Ashby',
    'W04': 'Vine City', 
    'W05': 'Omni Dome',
    'E01': 'Georgia State',
    'E02': 'King Memorial',
    'E03': 'Inman Park',
    'E04': 'Edgewood Candler Park',
    'E05': 'East Lake',
    'E06': 'Decatur',
    'E07': 'Avondale',
    'E08': 'Kensington',
    'E09': 'Indian Creek'
  };
  
  return stationMap[stationId] || stationId;
}

// Get GPS location
function getLocation() {
  console.log('Getting GPS location...');
  
  if (navigator.geolocation) {
    navigator.geolocation.getCurrentPosition(
      function(position) {
        var lat = position.coords.latitude;
        var lng = position.coords.longitude;
        console.log('GPS location found: ' + lat + ', ' + lng);
        
        // Send location back to watch
        Pebble.sendAppMessage({
          '10001': 'location_response',  // message_type
          '10005': Math.round(lat * 1000000),  // latitude
          '10006': Math.round(lng * 1000000)   // longitude
        });
      },
      function(error) {
        console.log('GPS error: ' + error.message);
        // Send default Atlanta coordinates if GPS fails
        // Send default coordinates
        Pebble.sendAppMessage({
          '10001': 'location_response', 
          '10005': Math.round(33.7537 * 1000000),  // Five Points
          '10006': Math.round(-84.3915 * 1000000)
        });
      },
      {
        timeout: 10000,
        enableHighAccuracy: true
      }
    );
  } else {
    console.log('Geolocation not supported');
    // Send default coordinates
    Pebble.sendAppMessage({
      '10001': 'location_response',
      '10005': Math.round(33.7537 * 1000000),
      '10006': Math.round(-84.3915 * 1000000) 
    });
  }
}

// Listen for messages from the watch app
Pebble.addEventListener('appmessage', function(e) {
  console.log('Received message from watch: ' + JSON.stringify(e.payload));
  
  var message = e.payload.dummy;
  
  if (message === 'request_arrivals') {
    var stationId = e.payload.station_id;  // Station ID
    var apiKey = e.payload.api_key;        // API Key
    
    console.log('Requesting arrivals for station: ' + stationId + ' with API key: ' + apiKey);
    
    // Check if we have cached data that's still fresh
    var now = Date.now();
    if (cachedApiResponse && (now - cacheTimestamp) < CACHE_DURATION) {
      console.log('Using cached API response');
      parseAndSendArrivals(cachedApiResponse, stationId);
      return;
    }
    
    // Use correct MARTA API format with apiKey parameter
    var url = MARTA_API_URL + '?apiKey=' + encodeURIComponent(apiKey);
    
    console.log('Making fresh API request to: ' + url);
    
    var xhr = new XMLHttpRequest();
    xhr.timeout = 10000; // 10 second timeout
    xhr.open('GET', url, true);
    
    xhr.onreadystatechange = function() {
      if (xhr.readyState === 4) {
        if (xhr.status === 200) {
          try {
            var response = JSON.parse(xhr.responseText);
            console.log('MARTA API raw response text:', xhr.responseText.substring(0, 500) + '...');
            console.log('MARTA API response array length:', response ? response.length : 'null');
            if (response && response.length > 0) {
              console.log('First response item:', JSON.stringify(response[0], null, 2));
              if (response.length > 1) {
                console.log('Second response item:', JSON.stringify(response[1], null, 2));
              }
            }
            
            if (response && response.length > 0) {
              // Cache the response
              cachedApiResponse = response;
              cacheTimestamp = Date.now();
              console.log('Cached API response with', response.length, 'records');
              
              // Parse and send data back to watch, filtered by station
              parseAndSendArrivals(response, stationId);
            } else {
              console.log('No train data available, using fallback');
              sendErrorToWatch(); // Will trigger fallback to schedules
            }
          } catch (error) {
            console.error('Error parsing MARTA API response:', error);
            sendErrorToWatch();
          }
        } else {
          console.error('MARTA API request failed with status:', xhr.status);
          sendErrorToWatch();
        }
      }
    };
    
    xhr.onerror = function() {
      console.error('Network error occurred');
      sendErrorToWatch();
    };
    
    xhr.ontimeout = function() {
      console.error('Request timed out');
      sendErrorToWatch();
    };
    
    xhr.send();
  } else if (message === 'get_location') {
    console.log('Location request received from watch');
    getLocation();
  }
});

function parseAndSendArrivals(apiResponse, requestedStationId) {
  // MARTA API returns an array of train arrivals for all stations
  // We need to filter by the requested station
  var arrivals = [];
  var targetStationName = getStationNameFromId(requestedStationId);
  
  console.log('Filtering arrivals for station ID:', requestedStationId, 'Name:', targetStationName);
  
  if (Array.isArray(apiResponse)) {
    var matchingTrains = [];
    
    // First, filter trains that match our target station EXACTLY
    for (var i = 0; i < apiResponse.length; i++) {
      var train = apiResponse[i];
      var trainStation = train.STATION || '';
      
      // Check if this train arrival is EXACTLY for our target station
      // Convert both to uppercase and normalize station names for exact matching
      var normalizedTrainStation = trainStation.toUpperCase().replace(' STATION', '');
      var normalizedTargetStation = targetStationName.toUpperCase().replace(' STATION', '');
      
      if (normalizedTrainStation === normalizedTargetStation) {
        matchingTrains.push(train);
      }
    }
    
    console.log('Found', matchingTrains.length, 'matching trains for station:', targetStationName);
    
    // Sort by waiting seconds (ascending - soonest first)
    matchingTrains.sort(function(a, b) {
      var aSeconds = parseInt(a.WAITING_SECONDS) || 9999;
      var bSeconds = parseInt(b.WAITING_SECONDS) || 9999;
      return aSeconds - bSeconds;
    });
    
    // Remove duplicates by train ID - keep the one with shortest wait time
    var uniqueTrains = [];
    var seenTrainIds = {};
    for (var i = 0; i < matchingTrains.length; i++) {
      var train = matchingTrains[i];
      var trainId = train.TRAIN_ID;
      if (!seenTrainIds[trainId]) {
        seenTrainIds[trainId] = true;
        uniqueTrains.push(train);
      }
    }
    
    console.log('After deduplication:', uniqueTrains.length, 'unique trains');
    
    // Now process the first 8 unique trains
    for (var i = 0; i < Math.min(uniqueTrains.length, 8); i++) {
      var train = uniqueTrains[i];
      
      // Direction is already a single letter in MARTA API (N, S, E, W)
      var directionLetter = train.DIRECTION || 'N';
      
      var arrival = {
        destination: train.DESTINATION || 'Unknown',
        waitingTime: train.WAITING_TIME || 'N/A',
        line: train.LINE || 'Unknown',
        direction: directionLetter
      };
      
      arrivals.push(arrival);
      console.log('Adding arrival:', JSON.stringify(arrival));
    }
  }
  
  // Send parsed data to watch
  var message = {
    'message_type': 'arrivals_success',
    'arrival_count': arrivals.length
  };
  
  // Add arrival data to message
  for (var i = 0; i < arrivals.length; i++) {
    message['dest_' + i] = arrivals[i].destination;
    message['time_' + i] = arrivals[i].waitingTime;
    message['line_' + i] = arrivals[i].line;
    message['dir_' + i] = arrivals[i].direction;
  }
  
  console.log('Sending arrivals to watch:', message);
  Pebble.sendAppMessage(message, function() {
    console.log('Arrivals sent successfully');
  }, function(e) {
    console.log('Failed to send arrivals: ' + e.error.message);
  });
}

function sendErrorToWatch() {
  console.log('Sending error to watch');
  Pebble.sendAppMessage({
    'message_type': 'arrivals_error'
  }, function() {
    console.log('Error message sent successfully');
  }, function(e) {
    console.log('Failed to send error message: ' + e.error.message);
  });
}

// App lifecycle events
Pebble.addEventListener('ready', function() {
  console.log('PebbleKit JS ready!');
});

Pebble.addEventListener('showConfiguration', function() {
  console.log('Showing configuration page');
  
  // Create a simple configuration page for API key
  var configUrl = 'data:text/html,<!DOCTYPE html><html><head><title>MARTA Rail Lines Config</title></head><body>' +
    '<h1>MARTA Rail Lines Configuration</h1>' +
    '<div style="padding: 20px;">' +
    '<label for="apiKey">MARTA API Key:</label><br>' +
    '<input type="text" id="apiKey" placeholder="Enter your MARTA API key" style="width: 300px; padding: 10px; margin: 10px 0;"><br>' +
    '<button onclick="saveConfig()" style="padding: 10px 20px; background: #007AFF; color: white; border: none; border-radius: 5px;">Save</button>' +
    '</div>' +
    '<script>' +
    'function saveConfig() {' +
    '  var apiKey = document.getElementById("apiKey").value;' +
    '  var return_to = getQueryParam("return_to", "pebblejs://close#");' +
    '  document.location = return_to + encodeURIComponent(JSON.stringify({apiKey: apiKey}));' +
    '}' +
    'function getQueryParam(variable, defaultValue) {' +
    '  var query = location.search.substring(1);' +
    '  var vars = query.split("&");' +
    '  for (var i = 0; i < vars.length; i++) {' +
    '    var pair = vars[i].split("=");' +
    '    if (pair[0] === variable) { return decodeURIComponent(pair[1]); }' +
    '  }' +
    '  return defaultValue || false;' +
    '}' +
    '</script>' +
    '</body></html>';
    
  Pebble.openURL(configUrl);
});

Pebble.addEventListener('webviewclosed', function(e) {
  console.log('Configuration window closed');
  
  if (e.response) {
    try {
      var config = JSON.parse(decodeURIComponent(e.response));
      console.log('Configuration data received:', config);
      
      // Send new API key to watch app
      if (config.apiKey) {
        Pebble.sendAppMessage({
          'message_type': 'config_update',
          'api_key': config.apiKey
        });
      }
    } catch (error) {
      console.error('Error parsing configuration:', error);
    }
  }
});
