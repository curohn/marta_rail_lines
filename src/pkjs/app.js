// PebbleKit JS for MARTA Rail Lines app

var MARTA_API_URL = "http://developer.itsmarta.com/RealtimeTrain/RestServiceNextTrain/GetRealtimeArrivals";

// Listen for messages from the watch app
Pebble.addEventListener('appmessage', function(e) {
  console.log('Received message from watch: ' + JSON.stringify(e.payload));
  
  var message = e.payload.dummy;
  
  if (message === 'request_arrivals') {
    var stationId = e.payload.station_id;  // Station ID
    var apiKey = e.payload.api_key;        // API Key
    
    console.log('Requesting arrivals for station: ' + stationId + ' with API key: ' + apiKey);
    
    // Make HTTP request to MARTA API
    var url = MARTA_API_URL + '?stationName=' + encodeURIComponent(stationId);
    
    var xhr = new XMLHttpRequest();
    xhr.open('GET', url, true);
    xhr.setRequestHeader('X-API-Key', apiKey);
    
    xhr.onreadystatechange = function() {
      if (xhr.readyState === 4) {
        if (xhr.status === 200) {
          try {
            var response = JSON.parse(xhr.responseText);
            console.log('MARTA API response:', response);
            
            // Parse and send data back to watch
            parseAndSendArrivals(response);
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
    
    xhr.send();
  }
});

function parseAndSendArrivals(apiResponse) {
  // MARTA API returns an array of train arrivals
  var arrivals = [];
  
  if (Array.isArray(apiResponse)) {
    for (var i = 0; i < Math.min(apiResponse.length, 8); i++) {
      var train = apiResponse[i];
      
      arrivals.push({
        destination: train.DESTINATION || 'Unknown',
        waitingTime: train.WAITING_TIME || 'N/A',
        line: train.LINE || 'Unknown',
        direction: train.DIRECTION || 'Unknown'
      });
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
  Pebble.sendAppMessage(message);
}

function sendErrorToWatch() {
  Pebble.sendAppMessage({
    'message_type': 'arrivals_error'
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
